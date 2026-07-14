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

//TODO
//no se si lo hace cpu
void pedido_escritura(int direccion_fisica, int cantidad_bytes, int bytes){
/*
    t_escritura_pendiente* escritura = malloc(sizeof(t_lectura_pendiente));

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
    agregar_a_paquete(paquete, lectura->buffer, cantidad_bytes)
*/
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
        }
        case DES_SUSPENDER_PROCESO: {
            t_buffer* buffer = recibir_buffer(memoria->fd_scheduler);
            uint32_t pid = extraer_uint32_del_buffer(buffer);
            des_suspender_proceso(pid);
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

            uint32_t direccion_fisica = extraer_uint32_del_buffer(buffer);
            uint32_t cantidad_bytes = extraer_uint32_del_buffer(buffer);
            uint32_t bytes = extraer_uint32_del_buffer(buffer);

            pedido_escritura(direccion_fisica, cantidad_bytes, bytes);
            break;
        }
        default: {
            log_warning(logger, "Opcode desconocido.");
            break;
        }
        }
    }
}