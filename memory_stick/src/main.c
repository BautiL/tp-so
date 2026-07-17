#include <utils/hello.h>
#include <stdlib.h>
#include <stdio.h>
#include <commons/log.h>
#include <commons/config.h>
#include <utils/utils.h>
#include <operaciones/operaciones.h>
#include <pthread.h>

t_log* logger_stick;
void* espacio_memoria; // bytes reales

void atender_peticion_cpu(int socket_cliente, t_log* logger) {
    op_code cod_op = recibir_operacion(socket_cliente);
    
    if (cod_op == -1) {
        log_warning(logger, "Un cliente se desconectó.");
        return;
    }

    switch (cod_op) {
        case HANDSHAKE_CPU:
            log_info(logger, "Nueva CPU conectada al Memory Stick!");
            // 1. Definimos la respuesta usando el enum de operaciones de tu utils.h
            op_code respuesta = HANDSHAKE_OK; 
            
            // 2. Enviamos el código crudo a través del socket
            if (send(socket_cliente, &respuesta, sizeof(op_code), 0) != sizeof(op_code)) {
                log_error(logger, "Error al enviar confirmación de handshake a la CPU.");
            }
            break;
        case HANDSHAKE_OK:
            log_info(logger, "Kernel memory conectada al Memory Stick!");

        case LECTURA_MEMORIA: {
            log_warning(logger, "DEBUG RED: ¡RECIBÍ UN PEDIDO DE KERNEL MEMORY!");
            t_buffer* buffer = recibir_buffer(socket_cliente);
            
            // 1. Extraemos TODO en el mismo orden que lo manda Memoria/CPU
            uint32_t pid = extraer_uint32_del_buffer(buffer); // <-- ¡FALTABA ESTO!
            uint32_t dir_fisica = extraer_uint32_del_buffer(buffer);
            uint32_t tamanio = extraer_uint32_del_buffer(buffer);
            destruir_buffer(buffer);

            log_info(logger, "Lectura: %d bytes en Dir %d (PID: %d)", tamanio, dir_fisica, pid);

            // 2. Leemos de nuestra RAM simulada (Asumo que leer() maneja tus offsets)
            void* datos = leer(dir_fisica, tamanio);

            // 3. Le mandamos los datos de vuelta a Kernel Memory INCLUYENDO PID Y TAMAÑO
            t_paquete* paquete_rta = crear_paquete(LECTURA_OK);
            agregar_a_paquete(paquete_rta, &pid, sizeof(uint32_t));     // <-- ¡NUEVO!
            agregar_a_paquete(paquete_rta, &tamanio, sizeof(uint32_t)); // <-- ¡NUEVO!
            agregar_a_paquete(paquete_rta, datos, tamanio);             // Adjuntamos el payload real
            
            enviar_paquete(paquete_rta, socket_cliente);
            eliminar_paquete(paquete_rta);

            free(datos); // Limpiamos el buffer temporal
            break;
        }

        case ESCRITURA_MEMORIA: {
            t_buffer* buffer = recibir_buffer(socket_cliente);
            uint32_t dir_fisica = extraer_uint32_del_buffer(buffer);
            uint32_t tamanio = extraer_uint32_del_buffer(buffer);
            
            // Extraemos los datos crudos
            void* datos_a_escribir = malloc(tamanio);
            extraer_de_buffer(buffer, datos_a_escribir, tamanio);
            destruir_buffer(buffer);

            log_info(logger, "Escritura: %d bytes en Dir %d", tamanio, dir_fisica);

            // 1. Escribimos en nuestra RAM simulada
            escribir(dir_fisica, datos_a_escribir, tamanio);
            free(datos_a_escribir);

            // 2. Le avisamos a la CPU que todo salió bien
            op_code rta_cpu = ESCRITURA_OK;
            send(socket_cliente, &rta_cpu, sizeof(op_code), 0);
            break;
        }

        default:
            log_warning(logger, "Operación desconocida");
            break;
    }
}

void* escuchar_al_kernel(void* arg) {
    int socket_kernel = *(int*)arg;
    
    log_info(logger_stick, "Hilo dedicado escuchando al Kernel Memory en socket %d", socket_kernel);
    
    while(1) {
        // Reutilizamos tu función perfecta, porque el protocolo es exactamente el mismo
        atender_peticion_cpu(socket_kernel, logger_stick); 
    }
    return NULL;
}

int main(int argc, char* argv[]) {
    // CHEQUEO DE SEGURIDAD VITAL: Si no le pasan el tamaño, argv[2] explota.
    if (argc < 3) {
        printf("Error: Faltan argumentos. Uso: ./memory_stick [Config] [Tamaño]\n");
        return EXIT_FAILURE;
    }

    saludar("memory_stick");
    logger_stick = log_create("stick.log", "MEMORY_STICK", 1, LOG_LEVEL_INFO);
    t_config* config = config_create(argv[1]); // Mejor usar el argumento
    
    int tamanio = atoi(argv[2]);
    espacio_memoria = malloc(tamanio);
    memset(espacio_memoria, 0, tamanio); // Llenamos la memoria de ceros al arrancar

    // 2. PASO A: Conectarse al Kernel Memory (Cliente)
    char* ip_kernel_memory = config_get_string_value(config, "IP_ESCUCHA_KERNEL_MEMORY");
    char* puerto_kernel_memory = config_get_string_value(config, "PUERTO_ESCUCHA_KERNEL_MEMORY");
    int fd_kernel = crear_conexion(ip_kernel_memory, puerto_kernel_memory);

    if (fd_kernel != -1) {
        op_code mi_id = HANDSHAKE_MEMORY_STICK;
        send(fd_kernel, &mi_id, sizeof(op_code), 0);
        log_info(logger_stick, "Handshake enviado al Kernel Memory.");
        op_code rta_handshake;
        recv(fd_kernel, &rta_handshake, sizeof(op_code), MSG_WAITALL);
        char* ip_escucha;
        char* puerto_escucha;

        switch(config_get_int_value(config, "NUMERO")) {
            case 1: {
                ip_escucha = config_get_string_value(config, "IP_ESCUCHA_MEMORY_STICK_1");
                puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA_MEMORY_STICK_1");
                break;
            }
            case 2: {
                ip_escucha = config_get_string_value(config, "IP_ESCUCHA_MEMORY_STICK_2");
                puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA_MEMORY_STICK_2");
                break;
            }
            case 3: {
                ip_escucha = config_get_string_value(config, "IP_ESCUCHA_MEMORY_STICK_3");
                puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA_MEMORY_STICK_3");
                break;
            }
            case 4: {
                ip_escucha = config_get_string_value(config, "IP_ESCUCHA_MEMORY_STICK_4");
                puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA_MEMORY_STICK_4");
                break;
            }
            default: {
                printf("Error: numero de mem_stick no contemplado");
                return EXIT_FAILURE;
            }
        }
        

        t_paquete* paquete_ms = crear_paquete(TAMANIO_STICK);
    
        // 1. Mandamos el tamaño
        agregar_a_paquete(paquete_ms, &tamanio, sizeof(int));

        // 2. Mandamos la IP (¡Primero el largo, después el texto!)
        int len_ip = strlen(ip_escucha) + 1;
        agregar_a_paquete(paquete_ms, &len_ip, sizeof(int));
        agregar_a_paquete(paquete_ms, ip_escucha, len_ip);

        // 3. Mandamos el Puerto (¡Primero el largo, después el texto!)
        int len_puerto = strlen(puerto_escucha) + 1;
        agregar_a_paquete(paquete_ms, &len_puerto, sizeof(int));
        agregar_a_paquete(paquete_ms, puerto_escucha, len_puerto);
        
        enviar_paquete(paquete_ms, fd_kernel);
        eliminar_paquete(paquete_ms);
        
        log_info(logger_stick, "Tamaño de %d bytes enviado al Kernel Memory.", tamanio);

        pthread_t hilo_kernel;
        pthread_create(&hilo_kernel, NULL, escuchar_al_kernel, &fd_kernel);
        pthread_detach(hilo_kernel);
    }

    char* puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA_MEMORY_STICK_1");
    int fd_servidor = iniciar_servidor("0.0.0.0", puerto_escucha);
    log_info(logger_stick, "Memory Stick iniciado con %d bytes. Esperando clientes...", tamanio);

    // DEJAMOS ATRAPADO AL HILO ACÁ: Atendiendo múltiples CPUs y al Kernel a la vez
    iniciar_multiplexacion(fd_servidor, logger_stick, atender_peticion_cpu);

    // El programa solo llega acá si se corta la multiplexación
    free(espacio_memoria);
    log_destroy(logger_stick);
    config_destroy(config);
    return 0;
}
