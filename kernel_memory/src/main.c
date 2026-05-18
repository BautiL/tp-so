#include <utils/hello.h>
#include <utils/utils.h>
#include "KernelMemory_conexion.h"
#include "instruccionesCpu/instruccionesCpu.h"
#include "logger/logger.h"

/*
void devolver_handshake(int socket_cliente, t_log* logger) {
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
            devolver_handshake(socket_cliente, logger);
            atender_cpu(socket_cliente);
            break;

        case HANDSHAKE_SWAP:
            log_info(logger, "Handshake recibido: SWAP.");
            devolver_handshake(socket_cliente, logger);
            break;
            
        case HANDSHAKE_KERNEL_SCHEDULER:
            log_info(logger, "Handshake recibido: Scheduler.");
            devolver_handshake(socket_cliente, logger);
            break;

        case HANDSHAKE_MEMORY_STICK:
            log_info(logger, "Handshake recibido: Memory Stick.");
            devolver_handshake(socket_cliente, logger);
            break;

        default:
            log_warning(logger, "Handshake desconocido o no autorizado.");
            close(socket_cliente);
            return;
    }
}

void atender_conexiones_multihilo(int fd_servidor, t_log* logger) {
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
*/
int main(int argc, char* argv[]) {
    saludar("kernel_memory");

    // 1. Inicialización
    iniciar_logger();
    //logger = log_create("kernel_memory.log", "MEMORY", 1, LOG_LEVEL_INFO);
    t_config* config = config_create("src/kernel_memory.config");

    if (config == NULL) {
        log_error(logger, "Error al cargar configuración");
        return EXIT_FAILURE;
    }

    // 2. Levantar el servidor
    char* puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");
    int fd_servidor = iniciar_servidor("0.0.0.0", puerto_escucha);

    // 3. Pasar el control a nuestra nueva abstracción
    // (El programa se va a quedar bloqueado adentro de esta función)
    atender_conexiones_multihilo(fd_servidor);

    // 4. Limpieza (Si por algún motivo el loop se rompe y llega hasta acá)
    log_destroy(logger);
    config_destroy(config);
    
    return EXIT_SUCCESS;
}
