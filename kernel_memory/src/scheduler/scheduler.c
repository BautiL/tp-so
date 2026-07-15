#include <utils/utils.h>
#include <commons/string.h>
#include "scheduler.h"
#include "../logger/logger.h"
#include "../procesos/procesos.h"
#include "../segmentos/segmentos.h"
#include "../memory_stick/memory_stick.h"

void enviar_peticion_lectura(int socket, int offset_ms, int desplazamiento_buffer, int bytes_a_leer){
    t_paquete *paquete = crear_paquete(LECTURA_MEMORIA);
    agregar_a_paquete(paquete, &offset_ms, sizeof(int));
    agregar_a_paquete(paquete, &desplazamiento_buffer, sizeof(int));
    agregar_a_paquete(paquete, &bytes_a_leer, sizeof(int));

    enviar_paquete(paquete, socket);

    eliminar_paquete(paquete);
}

void pedido_lectura(uint32_t pid, uint32_t direccion_fisica, uint32_t cantidad_bytes) {
    t_lectura_pendiente* lectura = malloc(sizeof(t_lectura_pendiente));

    lectura->pid = pid;
    lectura->buffer = malloc(cantidad_bytes);
    lectura->bytes_totales = cantidad_bytes;
    lectura->bytes_recibidos = 0;

    pthread_mutex_init(&lectura->mutex, NULL);
    sem_init(&lectura->sem_fin, 0, 0);

    char* key = string_itoa(pid);
    dictionary_put(memoria->lecturas_pendientes, key, lectura);

    int direccion_actual = direccion_fisica;
    int desplazamiento_buffer = 0;
    int bytes_restantes = cantidad_bytes;
    while (bytes_restantes > 0) {
        t_info_stick* ms = obtener_ms_por_direccion(direccion_actual);

        int offset_ms = direccion_actual - ms->base;
        int disponibles = ms->tamanio - offset_ms;

        int bytes_a_leer = (bytes_restantes < disponibles) ? bytes_restantes : disponibles;

        enviar_peticion_lectura(ms->socket_fd, offset_ms, desplazamiento_buffer, bytes_a_leer);

        direccion_actual += bytes_a_leer;
        bytes_restantes -= bytes_a_leer;
        desplazamiento_buffer += bytes_a_leer;
    }

    sem_wait(&lectura->sem_fin);
    dictionary_remove(memoria->lecturas_pendientes, key);
    pthread_mutex_destroy(&lectura->mutex);
    sem_destroy(&lectura->sem_fin);

    free(lectura->buffer);
    free(lectura);
    free(key);

    t_paquete* paquete = crear_paquete(LECTURA_OK);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    agregar_a_paquete(paquete, &cantidad_bytes, sizeof(int));
    agregar_a_paquete(paquete, lectura->buffer, cantidad_bytes);
}

bool pedido_escritura(uint32_t dir_fisica_inicial, uint32_t total_bytes, void* datos_a_escribir) {
    uint32_t bytes_restantes = total_bytes;
    uint32_t dir_actual = dir_fisica_inicial;
    uint32_t bytes_ya_enviados = 0;

    while (bytes_restantes > 0) {
        
        // 1. Buscamos qué stick tiene esta dirección (usá tu función de Memoria)
        t_info_stick* stick_actual = obtener_ms_por_direccion(dir_actual);
        
        if (stick_actual == NULL) {
            log_error(logger, "Falla física: La dirección %d no pertenece a ningún stick conectado.", dir_actual);
            return false; // Retornamos falso para avisar que falló
        }

        // 2. Calculamos el offset y cuánto podemos meter en este stick
        uint32_t offset_local = dir_actual - stick_actual->base;
        uint32_t espacio_libre_en_stick = stick_actual->tamanio - offset_local;
        
        uint32_t bytes_a_enviar_ahora;
        if (bytes_restantes < espacio_libre_en_stick) {
            bytes_a_enviar_ahora = bytes_restantes;
        } else {
            bytes_a_enviar_ahora = espacio_libre_en_stick;
        }

        log_info(logger, "IO -> Stick: Escribiendo fragmento de %d bytes en MS ID %d (Dir Física %d)", 
                 bytes_a_enviar_ahora, stick_actual->id, dir_actual);

        // 3. REBANADO: Copiamos solo la porción de datos
        void* fragmento_a_enviar = malloc(bytes_a_enviar_ahora);
        memcpy(fragmento_a_enviar, (char*)datos_a_escribir + bytes_ya_enviados, bytes_a_enviar_ahora);

        // 4. OPERATORIA DE RED: Armamos el paquete para el Memory Stick
        t_paquete* paquete = crear_paquete(ESCRITURA_MEMORIA);
        agregar_a_paquete(paquete, &offset_local, sizeof(uint32_t));
        agregar_a_paquete(paquete, &bytes_a_enviar_ahora, sizeof(uint32_t));
        agregar_a_paquete(paquete, fragmento_a_enviar, bytes_a_enviar_ahora); 
        
        enviar_paquete(paquete, stick_actual->socket_fd); // O el nombre de tu variable de socket
        eliminar_paquete(paquete);
        free(fragmento_a_enviar);

        // 5. ESPERAMOS CONFIRMACIÓN DEL STICK
        op_code rta = recibir_operacion(stick_actual->socket_fd);
        if (rta != ESCRITURA_OK) {
            log_error(logger, "El Memory Stick ID %d falló al escribir IO.", stick_actual->id);
            return false;
        }

        // 6. Avanzamos para el próximo fragmento
        bytes_restantes -= bytes_a_enviar_ahora;
        dir_actual += bytes_a_enviar_ahora;
        bytes_ya_enviados += bytes_a_enviar_ahora;
    }
    
    return true; // Todo se escribió perfecto
}

void atender_scheduler(int socket_scheduler) {

    while (1) {

        op_code codigo;

        int bytes = recv(socket_scheduler, &codigo, sizeof(op_code), MSG_WAITALL);

        if (bytes <= 0) {
            log_warning(logger, "Kernel desconectado.");
            close(socket_scheduler);
            return;
        }

        switch (codigo) {

        case CREAR_PROCESO: {
            t_buffer* buffer = recibir_buffer(memoria->fd_scheduler);

            int pid;
            extraer_de_buffer(buffer, &pid, sizeof(int));

            int length;
            extraer_de_buffer(buffer, &length, sizeof(int));

            char *path = malloc(length + 1);
            extraer_de_buffer(buffer, path, length);
            path[length] = '\0';

            eliminar_buffer(buffer);

            log_info(logger, "Solicitud de creación de proceso recibida: PID=%d, Path=%s", pid, path);

            crear_proceso(pid, length, path);

            t_paquete* paquete = crear_paquete(PROCESO_CREADO_OK);
            agregar_a_paquete(paquete, &pid, sizeof(int));
            enviar_paquete(paquete, memoria->fd_scheduler);
            eliminar_paquete(paquete);
            break;
        }
        case FINALIZAR_PROCESO: {
            t_buffer* buffer = recibir_buffer(memoria->fd_scheduler);

            int pid;
            extraer_de_buffer(buffer, &pid, sizeof(int));

            eliminar_buffer(buffer);
            finalizar_proceso(pid);
            break;
        }
        case CREAR_SEGMENTO: {
            t_buffer* buffer = recibir_buffer(memoria->fd_scheduler);

            int pid;
            extraer_de_buffer(buffer, &pid, sizeof(int));

            int sid;
            extraer_de_buffer(buffer, &sid, sizeof(int));

            int tamanio;
            extraer_de_buffer(buffer, &tamanio, sizeof(int));

            eliminar_buffer(buffer);
            crear_segmento(pid, sid, tamanio);
            break;
        }
        case ELIMINAR_SEGMENTO: {
            t_buffer* buffer = recibir_buffer(memoria->fd_scheduler);

            int pid;
            extraer_de_buffer(buffer, &pid, sizeof(int));

            int sid;
            extraer_de_buffer(buffer, &sid, sizeof(int));

            eliminar_buffer(buffer);
            eliminar_segmento(pid, sid);
            break;
        }
        case SUSPENDER_PROCESO: {
            t_buffer* buffer = recibir_buffer(memoria->fd_scheduler);
            uint32_t pid = extraer_uint32_del_buffer(buffer);
            suspender_proceso(pid);
            eliminar_buffer(buffer);
            break;
        }
        case DES_SUSPENDER_PROCESO: {
            t_buffer* buffer = recibir_buffer(memoria->fd_scheduler);
            uint32_t pid = extraer_uint32_del_buffer(buffer);
            des_suspender_proceso(pid);
            eliminar_buffer(buffer);
            break;
        }
        case LECTURA_MEMORIA: {
            t_buffer* buffer = recibir_buffer(memoria->fd_scheduler);

            uint32_t pid = extraer_uint32_del_buffer(buffer);
            uint32_t direccion_fisica = extraer_uint32_del_buffer(buffer);
            uint32_t cantidad_bytes = extraer_uint32_del_buffer(buffer);

            eliminar_buffer(buffer);

            pedido_lectura(pid, direccion_fisica, cantidad_bytes);
            break;
        }
        case ESCRITURA_MEMORIA: {
            t_buffer* buffer = recibir_buffer(memoria->fd_scheduler);
            
            uint32_t pid = extraer_uint32_del_buffer(buffer);
            uint32_t dir_logica = extraer_uint32_del_buffer(buffer);
            uint32_t cantidad_bytes = extraer_uint32_del_buffer(buffer);
            
            // EXTRAEMOS LOS CARACTERES CRUDOS DE IO
            void* datos = malloc(cantidad_bytes);
            extraer_de_buffer(buffer, datos, cantidad_bytes);
            eliminar_buffer(buffer);

            t_proceso* p = buscar_proceso(pid);
            bool escritura_exitosa = false;

            if (p != NULL && !p->suspendido) {
                // Traducción en vivo
                uint32_t num_seg = dir_logica / memoria_config->segment_max_size; 
                uint32_t offset = dir_logica % memoria_config->segment_max_size;

                char* key = string_itoa(num_seg);
                t_segmento* seg = dictionary_get(p->contexto->tabla_segmentos, key);
                free(key);

                if (seg != NULL) {
                    uint32_t dir_fisica_real = seg->base + offset;
                    
                    // ¡Acá usamos la nueva función!
                    escritura_exitosa = pedido_escritura(dir_fisica_real, cantidad_bytes, datos); 
                } else {
                    log_error(logger, "Segmentation Fault en IO STDIN: Segmento no existe");
                }
            } else {
                log_error(logger, "No se puede escribir STDIN porque el proceso está suspendido o es NULL");
            }

            free(datos);
            
            // Confirmamos al Scheduler para que pase a READY
            op_code codigo_rta = escritura_exitosa ? ESCRITURA_OK : ESCRITURA_NO;
            t_paquete* p_ok = crear_paquete(codigo_rta);
            agregar_a_paquete(p_ok, &pid, sizeof(uint32_t));
            enviar_paquete(p_ok, memoria->fd_scheduler);
            eliminar_paquete(p_ok);
            break;
        }
        default:
            log_warning(logger, "Operacion desconocida de Scheduler");
            break;
        }
    }
}