#include <utils/hello.h>
#include <stdlib.h>
#include <stdio.h>
#include <commons/log.h>
#include <commons/config.h>
#include <commons/string.h>
#include <utils/utils.h>
#include <operaciones/operaciones.h>
#include <pthread.h>

t_log* logger_stick;
void* espacio_memoria;
pthread_mutex_t mutex_espacio_memoria = PTHREAD_MUTEX_INITIALIZER;
int socket_kernel;
int memory_delay;

bool atender_peticion_cpu(int socket_cliente, t_log* logger) {
    op_code cod_op = recibir_operacion(socket_cliente);
    
    if (cod_op == -1) {
        if (socket_cliente == socket_kernel) {
            log_error(logger, "Kernel Memory desconectado.");
            exit(0);
        } else {
            log_warning(logger, "CPU desconectada del Memory Stick.");
        }
        return false;
    }

    switch (cod_op) {
        case HANDSHAKE_CPU:
            int id_cpu;
            recv(socket_cliente, &id_cpu, sizeof(int), MSG_WAITALL);
            log_info(logger, "## CPU %d conectada", id_cpu);
            op_code respuesta = HANDSHAKE_OK; 
            
            if (send(socket_cliente, &respuesta, sizeof(op_code), 0) != sizeof(op_code)) {
                log_error(logger, "Error al enviar confirmación de handshake a la CPU.");
            }
            break;
        case HANDSHAKE_OK:
            log_info(logger, "Conectado a Kernel Memory.");
            break;

        case LECTURA_MEMORIA: {
            usleep(memory_delay * 1000);
            t_buffer* buffer = recibir_buffer(socket_cliente);
            
            uint32_t pid = extraer_uint32_del_buffer(buffer);
            uint32_t dir_fisica = extraer_uint32_del_buffer(buffer);
            uint32_t tamanio = extraer_uint32_del_buffer(buffer);
            destruir_buffer(buffer);

            log_info(logger, "## Lectura de %d bytes", tamanio);

            void* datos = leer(dir_fisica, tamanio);

            t_paquete* paquete_rta = crear_paquete(LECTURA_OK);
            agregar_a_paquete(paquete_rta, &pid, sizeof(uint32_t));
            agregar_a_paquete(paquete_rta, &tamanio, sizeof(uint32_t));
            agregar_a_paquete(paquete_rta, datos, tamanio);
            
            enviar_paquete(paquete_rta, socket_cliente);
            eliminar_paquete(paquete_rta);

            free(datos);
            break;
        }

        case ESCRITURA_MEMORIA: {
            usleep(memory_delay * 1000);
            t_buffer* buffer = recibir_buffer(socket_cliente);
            uint32_t dir_fisica = extraer_uint32_del_buffer(buffer);
            uint32_t tamanio = extraer_uint32_del_buffer(buffer);
            
            void* datos_a_escribir = malloc(tamanio);
            extraer_de_buffer(buffer, datos_a_escribir, tamanio);
            destruir_buffer(buffer);

            log_info(logger, "## Escritura de %d bytes", tamanio);

            escribir(dir_fisica, datos_a_escribir, tamanio);
            free(datos_a_escribir);

            op_code rta_cpu = ESCRITURA_OK;
            send(socket_cliente, &rta_cpu, sizeof(op_code), 0);
            break;
        }

        default:
            log_warning(logger, "Operación desconocida");
            break;
    }

    return true;
}

void* escuchar_al_kernel(void* arg) {
    int socket_local = *(int*)arg; 
    log_info(logger_stick, "Hilo dedicado escuchando al Kernel Memory en socket %d", socket_local);
    
    while(1) {
        // Evaluamos el retorno por si el kernel se cae
        if (!atender_peticion_cpu(socket_local, logger_stick)) {
            break; 
        }
    }
    return NULL;
}

int main(int argc, char* argv[]) {
    if (argc < 3) {
        printf("Error: Faltan argumentos. Uso: ./memory_stick [Config] [Tamaño]\n");
        return EXIT_FAILURE;
    }

    saludar("memory_stick");
    logger_stick = log_create("stick.log", "MEMORY_STICK", 1, LOG_LEVEL_INFO);
    t_config* config = config_create(argv[1]); // Mejor usar el argumento
    
    int tamanio = atoi(argv[2]);
    espacio_memoria = malloc(tamanio);
    memset(espacio_memoria, 0, tamanio);

    memory_delay = config_get_int_value(config, "MEMORY_DELAY");
    char* ip_kernel_memory = config_get_string_value(config, "IP_ESCUCHA_KERNEL_MEMORY");
    char* puerto_kernel_memory = config_get_string_value(config, "PUERTO_ESCUCHA_KERNEL_MEMORY");
    int fd_kernel = crear_conexion(ip_kernel_memory, puerto_kernel_memory);
    socket_kernel = fd_kernel;
    char* ip_escucha;
    char* puerto_escucha;

    if (fd_kernel != -1) {
        op_code mi_handshake = HANDSHAKE_MEMORY_STICK;
        send(fd_kernel, &mi_handshake, sizeof(op_code), 0);
        log_info(logger_stick, "Handshake enviado al Kernel Memory.");
        op_code rta_handshake;
        recv(fd_kernel, &rta_handshake, sizeof(op_code), MSG_WAITALL);
        log_info(logger_stick, "## Conectado a Kernel Memory.");

        char* numero_stick = config_get_string_value(config, "NUMERO");
        
        char* key_ip = string_from_format("IP_ESCUCHA_MEMORY_STICK_%s", numero_stick);
        char* key_puerto = string_from_format("PUERTO_ESCUCHA_MEMORY_STICK_%s", numero_stick);
        
        ip_escucha = config_get_string_value(config, key_ip);
        puerto_escucha = config_get_string_value(config, key_puerto);
        
        free(key_ip);
        free(key_puerto);

        t_paquete* paquete_ms = crear_paquete(TAMANIO_STICK);
    
        agregar_a_paquete(paquete_ms, &tamanio, sizeof(int));

        int len_ip = strlen(ip_escucha) + 1;
        agregar_a_paquete(paquete_ms, &len_ip, sizeof(int));
        agregar_a_paquete(paquete_ms, ip_escucha, len_ip);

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

    int fd_servidor = iniciar_servidor("0.0.0.0", puerto_escucha);
    log_info(logger_stick, "Memory Stick iniciado con %d bytes. Esperando clientes...", tamanio);

    iniciar_multiplexacion(fd_servidor, logger_stick, atender_peticion_cpu);

    free(espacio_memoria);
    log_destroy(logger_stick);
    config_destroy(config);
    return 0;
}
