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

    // Abrimos el archivo en modo escritura/lectura binaria ("w+b").
    // Si no existe, lo crea. Si existe, lo pisa en blanco.
    archivo_swap = fopen(path, "w+b");
    if (archivo_swap == NULL) {
        log_error(logger, "Fallo al crear/abrir el archivo de SWAP en %s", path);
        exit(EXIT_FAILURE);
    }

    // ftruncate expande (o corta) el archivo al tamaño exacto de SWAP_FILE_SIZE
    if (ftruncate(fileno(archivo_swap), tamanio_swap) == -1) {
        log_error(logger, "Fallo al asignar el tamaño al archivo SWAP");
        fclose(archivo_swap);
        exit(EXIT_FAILURE);
    }

    // El enunciado dice: "se asume que inicia siempre libre, no siendo necesario 
    // que su contenido se tenga que limpiar explícitamente."
    log_info(logger, "Archivo SWAP listo con %d bytes", tamanio_swap);
}

void escribir_bloque_swap(uint32_t numero_bloque, void* datos) {
    uint32_t offset_en_archivo = numero_bloque * tamanio_bloque;

    // Nos movemos a la posición exacta del bloque
    fseek(archivo_swap, offset_en_archivo, SEEK_SET);
    
    // Escribimos los datos (siempre del tamaño de 1 bloque)
    fwrite(datos, tamanio_bloque, 1, archivo_swap);
    
    // Forzamos a que el sistema operativo baje los cambios al disco físico
    fflush(archivo_swap); 
}

// =======================================================
// LECTURA DE BLOQUE
// =======================================================
void* leer_bloque_swap(uint32_t numero_bloque) {
    uint32_t offset_en_archivo = numero_bloque * tamanio_bloque;
    
    // Reservamos la memoria temporal para guardar lo que leemos
    void* buffer = malloc(tamanio_bloque);

    // Nos movemos y leemos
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

                t_paquete* paquete_rta = crear_paquete(ESCRITURA_SWAP_OK);
                enviar_paquete(paquete_rta, socket_kernel);
                eliminar_paquete(paquete_rta);
                break;
            }

            case -1:
                log_error(logger, "El Kernel Memory se desconectó. Cerrando SWAP...");
                conectado = false;
                break;

            default:
                log_warning(logger, "Operación desconocida recibida en SWAP.");
                break;
        }
    }
}

int main(int argc, char* argv[]) {
    saludar("swap");

    // 1. Inicializar config y logger
    // (TIP: Poner argv[1] te permite pasarle el config por consola como pide el TP)
    t_config* config = iniciar_config(argc > 1 ? argv[1] : "../src/swap.config"); 
    t_log* logger = iniciar_logger();

    // 2. Extraer datos del config para el archivo SWAP
    char* path_swap = config_get_string_value(config, "SWAP_FILE_PATH");
    uint32_t size_swap = config_get_int_value(config, "SWAP_FILE_SIZE");
    uint32_t block_size = config_get_int_value(config, "BLOCK_SIZE");

    // 3. Inicializar el archivo en disco (le paso el logger por parámetro para que no tire error)
    inicializar_archivo_swap(path_swap, size_swap, block_size, logger);

    // 4. Conectarse al Kernel Memory
    conectarse_a_KernelMemory(config, logger);

    // 5. El enunciado dice: "Al iniciar, el módulo deberá informar al módulo Kernel Memory 
    // el tamaño de bloque y el tamaño total del SWAP"
    t_paquete* paquete_info = crear_paquete(INFO_SWAP); // Creá este enum en tu utils.h
    agregar_a_paquete(paquete_info, &tamanio_swap, sizeof(uint32_t));
    agregar_a_paquete(paquete_info, &tamanio_bloque, sizeof(uint32_t));
    enviar_paquete(paquete_info, fd_cliente_KernelMemory);
    eliminar_paquete(paquete_info);

    // 6. TRABAMOS LA EJECUCIÓN ACÁ: Escuchamos pedidos hasta que se corte la conexión
    atender_peticion_kernel_memory(fd_cliente_KernelMemory, logger);

    // 7. Cerrar todo (Solo llega acá si Kernel Memory se desconecta)
    if (archivo_swap != NULL) {
        fclose(archivo_swap);
    }
    limpiar_recursos(config, logger);

    return 0;
}
