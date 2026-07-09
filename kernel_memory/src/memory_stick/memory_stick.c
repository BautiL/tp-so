#include <utils/utils.h>
#include <commons/string.h>
#include "memory_stick.h"
#include "../estructuras/estructuras.h"
#include "../logger/logger.h"

void recibir_tamanio(int socket_memory_stick){
    int tamanio;
    recv(socket_memory_stick, &tamanio, sizeof(int), MSG_WAITALL);

    t_info_stick* memory_stick = malloc(sizeof(t_info_stick));
    memory_stick->socket_fd = socket_memory_stick;
    memory_stick->base = memoria->tamanio_total;
    memory_stick->limite = memoria->tamanio_total + tamanio;
    memory_stick->tamanio = tamanio;

    //fusiono con el ultimo bloque si hay
    t_bloque_memoria* ultimo_bloque = list_get(memoria->bloques_memoria, list_size(memoria->bloques_memoria) - 1);

    bool libre = ultimo_bloque->libre;

    if(!libre) {
        t_bloque_memoria *nuevo_bloque = malloc(sizeof(t_bloque_memoria));
        nuevo_bloque->base = memoria->tamanio_total;
        nuevo_bloque->tamanio = tamanio;
        nuevo_bloque->libre = false;
        nuevo_bloque->pid = -1;
        nuevo_bloque->sid = -1;
        list_add(memoria->bloques_memoria, nuevo_bloque);
    } else {
        ultimo_bloque->tamanio += tamanio;
    }

    list_add(memoria->memory_sticks, memory_stick);
    memoria->tamanio_total = memoria->tamanio_total + tamanio;

}

void recibir_bytes_lectura(int socket_ms) {
    t_buffer* buffer = recibir_buffer(socket_ms);

    uint32_t pid = extraer_uint32_del_buffer(buffer);
    uint32_t desplazamiento_buffer = extraer_uint32_del_buffer(buffer);
    uint32_t cantidad = extraer_uint32_del_buffer(buffer);

    t_lectura_pendiente* lectura = dictionary_get(memoria->lecturas_pendientes, string_itoa(pid));

    pthread_mutex_lock(&lectura->mutex);

    memcpy((char*)lectura->buffer + desplazamiento_buffer, (char*)buffer->stream + buffer->offset, cantidad);

    lectura->bytes_recibidos += cantidad;

    if(lectura->bytes_recibidos == lectura->bytes_totales)
        sem_post(&lectura->sem_fin);

    pthread_mutex_unlock(&lectura->mutex);

    eliminar_buffer(buffer);
}

/*
int recibir_bytes_lectura(int socket_memory_stick){
    t_buffer* buffer = recibir_buffer(socket_memory_stick);

    uint32_t pid = extraer_uint32_del_buffer(buffer);
    uint32_t cantidad_bytes = extraer_uint32_del_buffer(buffer);
    uint32_t bytes_lectura = extraer_uint32_del_buffer(buffer);

    eliminar_buffer(buffer);

    return bytes_lectura;
};
*/

t_info_stick* obtener_ms_por_direccion(int direccion_actual){
    for(int i = 0; i < list_size(memoria->memory_sticks); i++){
        t_info_stick* ms = list_get(memoria->memory_sticks, i);

        if(ms->base < direccion_actual && ms->limite > direccion_actual){
            return ms;
        }
    }
    return NULL;
}

void atender_memory_stick(int socket_memory_stick){

        while (1) {

        op_code codigo;

        int bytes = recv(socket_memory_stick, &codigo, sizeof(op_code), MSG_WAITALL);

        if (bytes <= 0) {
            log_warning(logger, "Memory Stick desconectado.");
            close(socket_memory_stick);
            int respuesta = MEMORIA_CORRUPTA;
            send(memoria->fd_scheduler, &respuesta, sizeof(op_code), 0);
            return;
        }

        switch(codigo) {

            //falta que el stick lo envie
            //organizar opcode en el utils
            case TAMANIO_STICK:
                recibir_tamanio(socket_memory_stick);
                int respuesta = MEMORIA_DISPONIBLE;
                send(memoria->fd_scheduler, &respuesta, sizeof(op_code), 0);
                break;

            case LECTURA_OK:
                recibir_bytes_lectura(socket_memory_stick);
                break;

            default:
                log_warning(logger, "Opcode desconocido.");
                break;
        }
    }
}