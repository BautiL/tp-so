#include <utils/hello.h>
#include <stdlib.h>
#include <stdio.h>
#include <commons/log.h>
#include <commons/config.h>
#include <utils/utils.h>
#include <operaciones/operaciones.h>

t_log* logger_stick;
void* espacio_memoria; // bytes reales

void atender_peticion_cpu(int socket_cliente, t_log* logger) {
    op_code cod_op;
    
    // Recibimos la petición
    if (recv(socket_cliente, &cod_op, sizeof(op_code), MSG_WAITALL) <= 0) {
        log_warning(logger, "Una CPU se desconectó.");
        close(socket_cliente);
        return;
    }

    switch (cod_op) {
        case HANDSHAKE_CPU:
            log_info(logger, "Nueva CPU conectada al Memory Stick!");
            // Le podemos responder un HANDSHAKE_OK
            break;

        case LECTURA_MEMORIA:
            // Lógica para leer de 'espacio_memoria' usando un offset
            log_info(logger, "Petición de lectura recibida");
            break;

        case ESCRITURA_MEMORIA:
            // Lógica para escribir en 'espacio_memoria'
            log_info(logger, "Petición de escritura recibida");
            break;

        default:
            log_warning(logger, "Operación desconocida");
            break;
    }
}

int main(int argc, char* argv[]) {
    saludar("memory_stick");
    // 1. Inicialización básica
    t_log* logger = log_create("stick.log", "MEMORY_STICK", 1, LOG_LEVEL_INFO);
    t_config* config = config_create("../src/stick.config");
    int tamanio = atoi(argv[2]);
    espacio_memoria = malloc(tamanio);

    // 2. PASO A: Conectarse al Kernel Memory (Cliente)
    char* ip_kernel_memory = config_get_string_value(config, "IP_KERNEL_MEMORY");
    char* puerto_kernel_memory = config_get_string_value(config, "PUERTO_KERNEL_MEMORY");
    int fd_kernel = crear_conexion(ip_kernel_memory, puerto_kernel_memory);

    if (fd_kernel != -1) {
        op_code mi_id = HANDSHAKE_MEMORY_STICK;
        send(fd_kernel, &mi_id, sizeof(op_code), 0);
        log_info(logger, "Handshake enviado al Kernel Memory.");
    }

    // 3. PASO B: Esperar a la CPU (Servidor)
    char* puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");
    int fd_servidor = iniciar_servidor("0.0.0.0", puerto_escucha);
    log_info(logger, "Esperando a la CPU...");

    int fd_cpu = esperar_cliente(fd_servidor);
    if (fd_cpu != -1) {
        op_code id_recibido;
        recv(fd_cpu, &id_recibido, sizeof(op_code), MSG_WAITALL);
        
        if (id_recibido == HANDSHAKE_CPU) {
            log_info(logger, "¡CPU conectada con éxito!");
            // Opcional: responder con un OK
            int ok = 1;
            send(fd_cpu, &ok, sizeof(int), 0);
        }
    }

    // 4. Limpieza final
    log_destroy(logger);
    config_destroy(config);
    return 0;
}
