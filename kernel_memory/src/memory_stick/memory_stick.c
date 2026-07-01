#include <utils/utils.h>
#include "memory_stick.h"
#include "../estructuras/estructuras.h"
#include "../logger/logger.h"

void recibir_tamanio(int socket_memory_stick){
    int tamanio;
    int bytes = recv(socket_memory_stick, &tamanio, sizeof(int), MSG_WAITALL);

    t_memory_stick* memory_stick = malloc(sizeof(t_memory_stick));
    memory_stick->base = memoria->tamanio_total;
    memory_stick->tamanio = tamanio;
    memory_stick->limite = memory_stick->base + memory_stick->tamanio;

    t_bloque_memoria* ultimo_bloque = list_get(memoria->bloques_memoria, list_size(memoria->bloques_memoria) - 1);

    bool libre = ultimo_bloque->libre;

    switch (libre){
        case false:
            t_bloque_memoria* nuevo_bloque = malloc(sizeof(t_bloque_memoria));
            nuevo_bloque->base = memoria->tamanio_total;
            nuevo_bloque->tamanio = tamanio;
            nuevo_bloque->libre = false;
            nuevo_bloque->pid = -1;
            nuevo_bloque->sid = -1;
            list_add(memoria->bloques_memoria, nuevo_bloque);
            break;
    
        default:
            ultimo_bloque->tamanio += tamanio  
            break;
    }

    list_add(memoria->memory_sticks, memory_stick);
    memoria->tamanio_total = memoria->tamanio_total + tamanio;

    //TODO
    //enviar mensaje a scheduler que hay mas memoria
    //char* respuesta = "OK";
    //send(socket_memory_stick, &respuesta, sizeof(respuesta), 0);
}

void recibir_bytes_lectura(int socket_memory_stick){
    t_buffer* buffer = recibir_buffer(socket_memory_stick);

    uint32_t pid = extraer_uint32_del_buffer(buffer);
    uint32_t cantidad_bytes = extraer_uint32_del_buffer(buffer);
    uint32_t bytes_lectura = extraer_uint32_del_buffer(buffer);

    t_paquete* paquete = crear_paquete(LECTURA_OK);
    agregar_a_paquete(paquete, pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, cantidad_bytes, sizeof(uint32_t));
    agregar_a_paquete(paquete, bytes_lectura, sizeof(uint32_t));

    //enviar a scheduler pero necesito el socket
    enviar_paquete(paquete, socket_scheduler);

    eliminar_paquete(paquete);
    destruir_buffer(buffer);
};


void atender_memory_stick(int socket_memory_stick){

        while (1) {

        op_code codigo;

        int bytes = recv(socket_memory_stick, &codigo, sizeof(op_code), MSG_WAITALL);

        if (bytes <= 0) {
            log_warning(logger, "Memory Stick desconectado.");
            close(socket_memory_stick);
            return;
        }

        switch(codigo) {

            case TAMAÑO_MEMORY_STICK:
                recibir_tamanio(socket_memory_stick);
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