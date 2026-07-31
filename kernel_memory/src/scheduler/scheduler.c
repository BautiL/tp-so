#include <utils/utils.h>
#include <commons/string.h>
#include "scheduler.h"
#include "../logger/logger.h"
#include "../procesos/procesos.h"
#include "../segmentos/segmentos.h"
#include "../memory_stick/memory_stick.h"

void enviar_peticion_lectura(uint32_t pid, int socket, int offset_ms, int bytes_a_leer){
    t_paquete *paquete = crear_paquete(LECTURA_MEMORIA);
    
    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, &offset_ms, sizeof(uint32_t));
    agregar_a_paquete(paquete, &bytes_a_leer, sizeof(uint32_t));

    enviar_paquete(paquete, socket);
    eliminar_paquete(paquete);
}

void pedido_lectura(uint32_t pid, uint32_t direccion_logica, uint32_t cantidad_bytes) {

    uint32_t direccion_fisica;

    if (!traducir_direccion_logica(pid, direccion_logica, cantidad_bytes, &direccion_fisica)) {
        log_error(logger, "Fallo al traducir dirección lógica %d del PID %d. Abortando lectura.",
                  direccion_logica, pid);

        t_paquete* p_error = crear_paquete(LECTURA_NO);
        agregar_a_paquete(p_error, &pid, sizeof(uint32_t));
        enviar_paquete(p_error, memoria->fd_scheduler);
        eliminar_paquete(p_error);
        return;
    }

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
    int bytes_restantes = cantidad_bytes;
    
    while (bytes_restantes > 0) {
        t_info_stick* ms = obtener_ms_por_direccion(direccion_actual);

        int offset_ms = direccion_actual - ms->base;
        int disponibles = ms->tamanio - offset_ms;
        int bytes_a_leer = (bytes_restantes < disponibles) ? bytes_restantes : disponibles;

        enviar_peticion_lectura(pid, ms->socket_fd, offset_ms, bytes_a_leer);

        pthread_mutex_unlock(&mutex_procesos_memoria);
        sem_wait(&lectura->sem_fin);
        pthread_mutex_lock(&mutex_procesos_memoria);

        direccion_actual += bytes_a_leer;
        bytes_restantes -= bytes_a_leer;
    }

    dictionary_remove(memoria->lecturas_pendientes, key);
    pthread_mutex_destroy(&lectura->mutex);
    sem_destroy(&lectura->sem_fin);

    t_paquete* paquete = crear_paquete(LECTURA_OK);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    agregar_a_paquete(paquete, &cantidad_bytes, sizeof(int));
    agregar_a_paquete(paquete, lectura->buffer, cantidad_bytes);
    enviar_paquete(paquete, memoria->fd_scheduler);
    eliminar_paquete(paquete);

    free(lectura->buffer);
    free(lectura);
    free(key);
}

bool pedido_escritura(uint32_t pid, uint32_t dir_logica_inicial, uint32_t total_bytes, void* datos_a_escribir) {

    uint32_t dir_fisica_inicial;

    if (!traducir_direccion_logica(pid, dir_logica_inicial, total_bytes, &dir_fisica_inicial)) {
        log_error(logger, "Fallo al traducir dirección lógica %d del PID %d. Abortando escritura.",
                  dir_logica_inicial, pid);
        return false;
    }

    uint32_t bytes_restantes = total_bytes;
    uint32_t dir_actual = dir_fisica_inicial;
    uint32_t bytes_ya_enviados = 0;

    while (bytes_restantes > 0) {
        
        t_info_stick* stick_actual = obtener_ms_por_direccion(dir_actual);
        
        if (stick_actual == NULL) {
            log_error(logger, "Falla física: La dirección %d no pertenece a ningún stick conectado.", dir_actual);
            return false;
        }

        uint32_t offset_local = dir_actual - stick_actual->base;
        uint32_t espacio_libre_en_stick = stick_actual->tamanio - offset_local;
        
        uint32_t bytes_a_enviar_ahora;
        if (bytes_restantes < espacio_libre_en_stick) {
            bytes_a_enviar_ahora = bytes_restantes;
        } else {
            bytes_a_enviar_ahora = espacio_libre_en_stick;
        }

        log_info(logger, "IO -> Stick: Escribiendo fragmento de %d bytes", bytes_a_enviar_ahora);

        void* fragmento_a_enviar = malloc(bytes_a_enviar_ahora);
        memcpy(fragmento_a_enviar, (char*)datos_a_escribir + bytes_ya_enviados, bytes_a_enviar_ahora);

        t_paquete* paquete = crear_paquete(ESCRITURA_MEMORIA);
        agregar_a_paquete(paquete, &offset_local, sizeof(uint32_t));
        agregar_a_paquete(paquete, &bytes_a_enviar_ahora, sizeof(uint32_t));
        agregar_a_paquete(paquete, fragmento_a_enviar, bytes_a_enviar_ahora); 
        
        enviar_paquete(paquete, stick_actual->socket_fd);
        eliminar_paquete(paquete);
        free(fragmento_a_enviar);

        sem_wait(&sem_escritura_ms);
        bytes_restantes -= bytes_a_enviar_ahora;
        dir_actual += bytes_a_enviar_ahora;
        bytes_ya_enviados += bytes_a_enviar_ahora;
    }
    
    return true;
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
            t_buffer* buffer = recibir_buffer(socket_scheduler);

            int pid;
            extraer_de_buffer(buffer, &pid, sizeof(int));

            int length;
            extraer_de_buffer(buffer, &length, sizeof(int));

            char *path = malloc(length + 1);
            extraer_de_buffer(buffer, path, length);
            path[length] = '\0';

            eliminar_buffer(buffer);

            log_info(logger, "Solicitud de creación de proceso recibida: PID=%d, Path=%s", pid, path);

            pthread_mutex_lock(&mutex_procesos_memoria);
            crear_proceso(pid, length, path);
            pthread_mutex_unlock(&mutex_procesos_memoria);

            t_paquete* paquete = crear_paquete(PROCESO_CREADO_OK);
            agregar_a_paquete(paquete, &pid, sizeof(int));
            enviar_paquete(paquete, socket_scheduler);
            eliminar_paquete(paquete);
            break;
        }
        case FINALIZAR_PROCESO: {
            t_buffer* buffer = recibir_buffer(socket_scheduler);

            int pid;
            extraer_de_buffer(buffer, &pid, sizeof(int));

            eliminar_buffer(buffer);
            pthread_mutex_lock(&mutex_procesos_memoria);
            finalizar_proceso(pid);
            pthread_mutex_unlock(&mutex_procesos_memoria);
            break;
        }
        case CREAR_SEGMENTO: {
            t_buffer* buffer = recibir_buffer(socket_scheduler);

            int pid;
            extraer_de_buffer(buffer, &pid, sizeof(int));

            int sid;
            extraer_de_buffer(buffer, &sid, sizeof(int));

            int tamanio;
            extraer_de_buffer(buffer, &tamanio, sizeof(int));

            eliminar_buffer(buffer);
            pthread_mutex_lock(&mutex_procesos_memoria);
            crear_segmento(pid, sid, tamanio);
            pthread_mutex_unlock(&mutex_procesos_memoria);
            
            break;
        }
        case ELIMINAR_SEGMENTO: {
            t_buffer* buffer = recibir_buffer(socket_scheduler);

            int pid;
            extraer_de_buffer(buffer, &pid, sizeof(int));

            int sid;
            extraer_de_buffer(buffer, &sid, sizeof(int));

            eliminar_buffer(buffer);
            pthread_mutex_lock(&mutex_procesos_memoria);
            eliminar_segmento(pid, sid);
            pthread_mutex_unlock(&mutex_procesos_memoria);

            t_paquete* a_enviar = crear_paquete(SEGMENTO_ELIMINADO);
            agregar_a_paquete(a_enviar, &pid, sizeof(int));
            enviar_paquete(a_enviar, socket_scheduler);
            eliminar_paquete(a_enviar);
            
            break;
        }
        case SUSPENDER_PROCESO: {
            t_buffer* buffer = recibir_buffer(memoria->fd_scheduler);
            uint32_t pid = extraer_uint32_del_buffer(buffer);
            pthread_mutex_lock(&mutex_procesos_memoria);
            bool ok = suspender_proceso(pid);
            pthread_mutex_unlock(&mutex_procesos_memoria);
            eliminar_buffer(buffer);

            t_paquete* p = crear_paquete(ok ? SUSPENSION_OK : SUSPENSION_NO);
            agregar_a_paquete(p, &pid, sizeof(uint32_t));
            enviar_paquete(p, memoria->fd_scheduler);
            eliminar_paquete(p);
            break;
        }
        case DES_SUSPENDER_PROCESO: {
            t_buffer* buffer = recibir_buffer(socket_scheduler);
            uint32_t pid = extraer_uint32_del_buffer(buffer);
            pthread_mutex_lock(&mutex_procesos_memoria);
            des_suspender_proceso(pid);
            pthread_mutex_unlock(&mutex_procesos_memoria);
            eliminar_buffer(buffer);
            break;
        }
        case LECTURA_MEMORIA: {
            t_buffer* buffer = recibir_buffer(socket_scheduler);

            uint32_t pid = extraer_uint32_del_buffer(buffer);
            uint32_t direccion_logica = extraer_uint32_del_buffer(buffer);
            uint32_t cantidad_bytes = extraer_uint32_del_buffer(buffer);

            eliminar_buffer(buffer);

            pthread_mutex_lock(&mutex_procesos_memoria);
            pedido_lectura(pid, direccion_logica, cantidad_bytes);
            pthread_mutex_unlock(&mutex_procesos_memoria);
            break;
        }
        case ESCRITURA_MEMORIA: {
            t_buffer* buffer = recibir_buffer(socket_scheduler);

            uint32_t pid = extraer_uint32_del_buffer(buffer);
            uint32_t direccion_logica = extraer_uint32_del_buffer(buffer);
            uint32_t cantidad_bytes = extraer_uint32_del_buffer(buffer);

            void* datos = malloc(cantidad_bytes);
            extraer_de_buffer(buffer, datos, cantidad_bytes);
            eliminar_buffer(buffer);

            pthread_mutex_lock(&mutex_procesos_memoria);
            bool escritura_exitosa = pedido_escritura(pid, direccion_logica, cantidad_bytes, datos);
            pthread_mutex_unlock(&mutex_procesos_memoria);
            free(datos);

            op_code codigo_rta = escritura_exitosa ? ESCRITURA_OK : ESCRITURA_NO;
            t_paquete* p_ok = crear_paquete(codigo_rta);
            agregar_a_paquete(p_ok, &pid, sizeof(uint32_t));
            enviar_paquete(p_ok, socket_scheduler);
            eliminar_paquete(p_ok);
            break;
        }
        default:
            log_warning(logger, "Operacion desconocida de Scheduler");
            break;
        }
    }
}