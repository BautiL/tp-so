#include <utils/utils.h>
#include "scheduler.h"
#include "../logger/logger.h"

void pedido_lectura(int socket_scheduler){

    t_buffer* buffer = recibir_buffer(socket_scheduler);

    uint32_t pid = extraer_uint32_del_buffer(buffer);
    uint32_t direccion_fisica = extraer_uint32_del_buffer(buffer);
    uint32_t cantidad_bytes = extraer_uint32_del_buffer(buffer);

    t_paquete* paquete = crear_paquete(CONSULTA_STICK_POR_DIRECCION);
    uint32_t pid_value = pid;
    uint32_t direccion_fisica_value = direccion_fisica;
    uint32_t cantidad_bytes_value = cantidad_bytes;
    agregar_a_paquete(paquete, &pid_value, sizeof(uint32_t));
    agregar_a_paquete(paquete, &direccion_fisica_value, sizeof(uint32_t));
    agregar_a_paquete(paquete, &cantidad_bytes_value, sizeof(uint32_t));

    //se debe calcular a que memory stick llamar y enviar el paquete
    //enviar_paquete(paquete, socket de memory stick);

    eliminar_paquete(paquete);
    eliminar_buffer(buffer);
}

void pedido_escritura(int socket_scheduler){
    t_buffer* buffer = recibir_buffer(socket_scheduler);

    uint32_t direccion_fisica = extraer_uint32_del_buffer(buffer);
    uint32_t cantidad_bytes = extraer_uint32_del_buffer(buffer);
    uint32_t bytes_escritura = extraer_uint32_del_buffer(buffer);

    t_paquete* paquete = crear_paquete(CONSULTA_STICK_POR_DIRECCION);
    uint32_t direccion_fisica_value = direccion_fisica;
    uint32_t cantidad_bytes_value = cantidad_bytes;
    uint32_t bytes_escritura_value = bytes_escritura;
    agregar_a_paquete(paquete, &direccion_fisica_value, sizeof(uint32_t));
    agregar_a_paquete(paquete, &cantidad_bytes_value, sizeof(uint32_t));
    agregar_a_paquete(paquete, &bytes_escritura_value, sizeof(uint32_t));

    //se debe calcular a que memory stick/s llamar y enviar el paquete
    //enviar_paquete(paquete, socket/s de memory stick/s);

    eliminar_paquete(paquete);
    eliminar_buffer(buffer);
}

void atender_scheduler(int socket_scheduler){

        while (1) {

        op_code codigo;

        int bytes = recv(socket_scheduler, &codigo, sizeof(op_code), MSG_WAITALL);

        if (bytes <= 0) {
            log_warning(logger, "Kernel desconectado.");
            close(socket_scheduler);
            return;
        }

        switch(codigo) {

            case LECTURA_MEMORIA:
                pedido_lectura(socket_scheduler);
                break;
           
            case ESCRITURA_MEMORIA:
                pedido_escritura(socket_scheduler);
                break;

            default:
                log_warning(logger, "Opcode desconocido.");
                break;
        }
    }
}