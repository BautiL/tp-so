#include <utils/utils.h>
#include "kernel_memory_conexion.h"
#include "cpu/cpu.h"
#include "scheduler/scheduler.h"
#include "memory_stick/memory_stick.h"
#include "logger/logger.h"
#include "estructuras/estructuras.h"
#include "swap/swap.h"

void devolver_handshake(int socket_cliente) {
    op_code respuesta = HANDSHAKE_OK;
    
    // Enviamos la confirmación al cliente
    int bytes_enviados = send(socket_cliente, &respuesta, sizeof(op_code), 0);
    
    if (bytes_enviados > 0) {
        log_info(logger, "Handshake respondido correctamente al socket %d", socket_cliente);
    } else {
        log_error(logger, "Error al intentar responder el handshake al socket %d", socket_cliente);
    }
}

void atender_cliente_nuevo(void* arg) {
    int socket_cliente = *(int*)arg;
    free(arg); 

    op_code codigo_handshake;
    int bytes = recv(socket_cliente, &codigo_handshake, sizeof(op_code), MSG_WAITALL);

    if (bytes <= 0) {
        log_warning(logger, "Cliente desconectado antes del handshake.");
        close(socket_cliente);
        return;
    }

    // Identificamos quién es y llamamos a la genérica
    switch (codigo_handshake) {
        case HANDSHAKE_CPU:
            log_info(logger, "Handshake recibido: CPU.");
            send(socket_cliente, &memoria_config->segment_max_size, sizeof(int), 0);
            atender_cpu(socket_cliente);
            break;

        case HANDSHAKE_SWAP:
            log_info(logger, "Handshake recibido: SWAP.");
            
            // 1. Le contestamos al SWAP que lo aceptamos
            devolver_handshake(socket_cliente);

            // 2. Esperamos que el SWAP nos mande su información inicial (INFO_SWAP)
            op_code codigo_info;
            int bytes = recv(socket_cliente, &codigo_info, sizeof(op_code), MSG_WAITALL);
            
            if (bytes > 0 && codigo_info == INFO_SWAP) {
                // 3. Extraemos los tamaños, armamos el Bitmap y guardamos el socket
                // globalmente en fd_cliente_swap para usarlo más adelante.
                recibir_info(socket_cliente); 
            } else {
                log_error(logger, "Fallo en la conexión: Se esperaba INFO_SWAP del módulo SWAP.");
            }
            
            // ¡Y listo! No llamamos a atender_swap() ni creamos hilos. 
            // El case termina acá y el socket queda abierto y guardado.
            break;
            
        case HANDSHAKE_KERNEL_SCHEDULER:
            log_info(logger, "Handshake recibido: Scheduler.");
            memoria->fd_scheduler = socket_cliente;
            devolver_handshake(socket_cliente);
            atender_scheduler(socket_cliente);
            break;

        case HANDSHAKE_MEMORY_STICK:
            log_info(logger, "Handshake recibido: Memory Stick.");
            devolver_handshake(socket_cliente);
            atender_memory_stick(socket_cliente);
            break;

        default:
            log_warning(logger, "Handshake desconocido o no autorizado.");
            close(socket_cliente);
            return;
    }
}

void atender_conexiones_multihilo(int fd_servidor) {
    log_info(logger, "Servidor multihilo listo para recibir conexiones.");

    while (1) {
        int socket_cliente = esperar_cliente(fd_servidor);
        
        if (socket_cliente != -1) {
            // Reservamos memoria para el socket
            int* socket_para_hilo = malloc(sizeof(int));
            *socket_para_hilo = socket_cliente;

            // Creamos el hilo
            pthread_t hilo_cliente;
            // Nota: atender_cliente_nuevo debe estar definida antes que esta función
            pthread_create(&hilo_cliente, NULL, (void*)atender_cliente_nuevo, socket_para_hilo);
            
            // Desvinculamos el hilo
            pthread_detach(hilo_cliente); 
        }
    }
}