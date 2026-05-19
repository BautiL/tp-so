#include <utils/utils.h>
#include "scheduler.h"
#include "../logger/logger.h"

void pedido_lectura(int socket_kernel){
    char* respuesta = "OK";
    send(socket_kernel, &respuesta, sizeof(respuesta), 0);
}

void pedido_escritura(int socket_kernel){
    char* respuesta = "OK";
    send(socket_kernel, &respuesta, sizeof(respuesta), 0);
}

void devolver_espacio_libre(int socket_kernel){
    int respuesta = 1024;
    send(socket_kernel, &respuesta, sizeof(respuesta), 0);
}

void atender_kernel(int socket_kernel){

        while (1) {

        op_code codigo;

        int bytes = recv(socket_kernel, &codigo, sizeof(op_code), MSG_WAITALL);

        if (bytes <= 0) {
            log_warning(logger, "Kernel desconectado.");
            close(socket_kernel);
            return;
        }

        switch(codigo) {

            case SOLICITUD_LECTURA:
                pedido_lectura(socket_kernel);
                break;
           
            case SOLICITUD_ESCRITURA:
                pedido_lectura(socket_kernel);
                break;

            case ESPACIO_LIBRE:
                devolver_espacio_libre(socket_kernel);
                break;

            default:
                log_warning(logger, "Opcode desconocido.");
                break;
        }
    }
}