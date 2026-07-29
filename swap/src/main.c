#include <utils/hello.h>
#include "Swap_Conexion.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdint.h>
#include <string.h>
#include <commons/config.h>
#include <commons/log.h>
#include <utils/utils.h>

FILE* archivo_swap;
uint32_t tamanio_swap;
uint32_t tamanio_bloque;

extern int fd_cliente_KernelMemory;

void inicializar_archivo_swap(char* path, uint32_t size, uint32_t block_size, t_log* logger) {
    tamanio_swap = size;
    tamanio_bloque = block_size;

    archivo_swap = fopen(path, "w+b");
    if (archivo_swap == NULL) {
        log_error(logger, "Fallo al crear/abrir el archivo de SWAP en %s", path);
        exit(EXIT_FAILURE);
    }

    if (ftruncate(fileno(archivo_swap), tamanio_swap) == -1) {
        log_error(logger, "Fallo al asignar el tamaño al archivo SWAP");
        fclose(archivo_swap);
        exit(EXIT_FAILURE);
    }

    log_info(logger, "Archivo SWAP listo con %d bytes", tamanio_swap);
}

void escribir_bloque_swap(uint32_t numero_bloque, void* datos) {
    uint32_t offset_en_archivo = numero_bloque * tamanio_bloque;

    fseek(archivo_swap, offset_en_archivo, SEEK_SET);
    
    fwrite(datos, tamanio_bloque, 1, archivo_swap);
    
    fflush(archivo_swap); 
}

void* leer_bloque_swap(uint32_t numero_bloque) {
    uint32_t offset_en_archivo = numero_bloque * tamanio_bloque;
    
    void* buffer = malloc(tamanio_bloque);

    fseek(archivo_swap, offset_en_archivo, SEEK_SET);
    fread(buffer, tamanio_bloque, 1, archivo_swap);

    return buffer;
}

void atender_peticion_kernel_memory(int socket_kernel, t_log* logger) {
    bool conectado = true;

    log_info(logger, "Esperando peticiones del Kernel Memory...");

    while (conectado) {
        op_code cod_op = recibir_operacion(socket_kernel);
        
        switch (cod_op) {
            case LECTURA_SWAP: {
                t_buffer* buffer = recibir_buffer(socket_kernel);
                uint32_t numero_bloque = extraer_uint32_del_buffer(buffer);
                destruir_buffer(buffer);

                log_info(logger, "## Lectura del bloque: %d", numero_bloque);

                void* datos_leidos = leer_bloque_swap(numero_bloque);

                t_paquete* paquete_rta = crear_paquete(LECTURA_SWAP_OK);
                agregar_a_paquete(paquete_rta, datos_leidos, tamanio_bloque);
                enviar_paquete(paquete_rta, socket_kernel);
                
                eliminar_paquete(paquete_rta);
                free(datos_leidos);
                break;
            }

            case ESCRITURA_SWAP: {
                t_buffer* buffer = recibir_buffer(socket_kernel);
                uint32_t numero_bloque = extraer_uint32_del_buffer(buffer);
                
                void* datos_a_escribir = malloc(tamanio_bloque);
                extraer_de_buffer(buffer, datos_a_escribir, tamanio_bloque);
                destruir_buffer(buffer);

                log_info(logger, "## Escritura del bloque: %d", numero_bloque);

                escribir_bloque_swap(numero_bloque, datos_a_escribir);
                free(datos_a_escribir);

                op_code rta = ESCRITURA_SWAP_OK;
                send(socket_kernel, &rta, sizeof(op_code), 0);
                break;
            }

            case -1: {
                log_error(logger, "Kernel memory desconectado");
                exit(0);
            }

            default:
                log_warning(logger, "Operación desconocida recibida en SWAP: %d.", cod_op);
                break;
        }
    }
}

int main(int argc, char* argv[]) {
    saludar("swap");

    t_config* config = iniciar_config(argc > 1 ? argv[1] : "../src/swap.config"); 
    t_log* logger = iniciar_logger();

    char* path_swap = config_get_string_value(config, "SWAP_FILE_PATH");
    uint32_t size_swap = config_get_int_value(config, "SWAP_FILE_SIZE");
    uint32_t block_size = config_get_int_value(config, "BLOCK_SIZE");

    inicializar_archivo_swap(path_swap, size_swap, block_size, logger);

    conectarse_a_KernelMemory(config, logger);

    t_paquete* paquete_info = crear_paquete(INFO_SWAP); // Creá este enum en tu utils.h
    agregar_a_paquete(paquete_info, &tamanio_swap, sizeof(uint32_t));
    agregar_a_paquete(paquete_info, &tamanio_bloque, sizeof(uint32_t));
    enviar_paquete(paquete_info, fd_cliente_KernelMemory);
    eliminar_paquete(paquete_info);

    atender_peticion_kernel_memory(fd_cliente_KernelMemory, logger);

    if (archivo_swap != NULL) {
        fclose(archivo_swap);
    }
    limpiar_recursos(config, logger);

    return 0;
}
