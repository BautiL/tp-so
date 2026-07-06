#include <utils/utils.h>
#include "memory_stick.h"
#include "../estructuras/estructuras.h"
#include "../logger/logger.h"

void recibir_tamanio(int socket_memory_stick){
    int tamanio;
    int bytes = recv(socket_memory_stick, &tamanio, sizeof(int), MSG_WAITALL);

    t_info_stick* memory_stick = malloc(sizeof(t_info_stick));
    memory_stick->socket_fd = socket_memory_stick;
    memory_stick->base = memoria->tamanio_total;
    memory_stick->limite = memoria->tamanio_total + tamanio;
    memory_stick->tamanio = tamanio;

    list_add(memoria->memory_sticks, memory_stick);
    memoria->tamanio_total = memoria->tamanio_total + tamanio;
    //char* respuesta = "OK";
    //send(socket_memory_stick, &respuesta, sizeof(respuesta), 0);
}

void recibir_bytes_lectura(int socket_memory_stick){
    t_buffer* buffer = recibir_buffer(socket_memory_stick);

    uint32_t pid = extraer_uint32_del_buffer(buffer);
    uint32_t cantidad_bytes = extraer_uint32_del_buffer(buffer);
    uint32_t bytes_lectura = extraer_uint32_del_buffer(buffer);

    t_paquete* paquete = crear_paquete(LECTURA_OK);
    uint32_t pid_value = pid;
    uint32_t cantidad_bytes_value = cantidad_bytes;
    uint32_t bytes_lectura_value = bytes_lectura;
    agregar_a_paquete(paquete, &pid_value, sizeof(uint32_t));
    agregar_a_paquete(paquete, &cantidad_bytes_value, sizeof(uint32_t));
    agregar_a_paquete(paquete, &bytes_lectura_value, sizeof(uint32_t));

    // TODO: forward this response to the scheduler once a dispatcher socket is available.

    eliminar_paquete(paquete);
    eliminar_buffer(buffer);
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

            case CONSULTA_STICK_POR_DIRECCION:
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