#include <utils/utils.h>
#include <commons/log.h>
#include <commons/bitarray.h>
#include "../logger/logger.h"
#include "../estructuras/estructuras.h"
#include "../procesos/procesos.h"
#include "swap.h"
#include "memory_stick/memory_stick.h"
#include "segmentos/segmentos.h"

int fd_cliente_swap = -1;

void recibir_info(int socket_swap) {
    fd_cliente_swap = socket_swap;
    
    t_buffer* buffer = recibir_buffer(socket_swap);
    swap->tamanio_total_swap = extraer_uint32_del_buffer(buffer);
    swap->tamanio_bloque_swap = extraer_uint32_del_buffer(buffer);
    eliminar_buffer(buffer);

    pthread_mutex_lock(&mutex_procesos_memoria);

    uint32_t cantidad_bloques = swap->tamanio_total_swap / swap->tamanio_bloque_swap;
    swap->cantidad_bloques = cantidad_bloques; 

    size_t bytes_bitmap = (cantidad_bloques / 8) + (cantidad_bloques % 8 != 0 ? 1 : 0);
    void* puntero_bitmap = calloc(1, bytes_bitmap);
    swap->bitmap_swap = bitarray_create_with_mode(puntero_bitmap, bytes_bitmap, MSB_FIRST);

    pthread_mutex_unlock(&mutex_procesos_memoria);

    log_info(logger, "SWAP conectado. Tamaño total: %u bytes | Bloques: %u", 
             swap->tamanio_total_swap, cantidad_bloques);
}

uint32_t obtener_bloque_libre_swap() {
    for (uint32_t i = 0; i < swap->cantidad_bloques; i++) {
        if (!bitarray_test_bit(swap->bitmap_swap, i)) {
            bitarray_set_bit(swap->bitmap_swap, i); // lo marcamos como ocupado
            return i;
        }
    }
    log_error(logger, "Fallo Crítico: No hay bloques libres en SWAP.");
    return -1; 
}

void liberar_bloque_swap(uint32_t indice_bloque) {
    bitarray_clean_bit(swap->bitmap_swap, indice_bloque);
}

void enviar_bloque_swap(uint32_t numero_bloque, void* datos) {
    t_paquete* paquete = crear_paquete(ESCRITURA_SWAP);
    agregar_a_paquete(paquete, &numero_bloque, sizeof(uint32_t));
    agregar_a_paquete(paquete, datos, swap->tamanio_bloque_swap); 
    
    enviar_paquete(paquete, fd_cliente_swap);
    eliminar_paquete(paquete);

    op_code codigo;
    recv(fd_cliente_swap, &codigo, sizeof(op_code), MSG_WAITALL);
    
    if (codigo != ESCRITURA_SWAP_OK) {
        log_error(logger, "Error al escribir el bloque %d en SWAP", numero_bloque);
    }
}

void* pedir_bloque_al_swap(uint32_t numero_bloque) {
    t_paquete* paquete = crear_paquete(LECTURA_SWAP);
    agregar_a_paquete(paquete, &numero_bloque, sizeof(uint32_t));
    enviar_paquete(paquete, fd_cliente_swap);
    eliminar_paquete(paquete);

    op_code codigo;
    recv(fd_cliente_swap, &codigo, sizeof(op_code), MSG_WAITALL);
    
    if (codigo == LECTURA_SWAP_OK) {
        t_buffer* buffer = recibir_buffer(fd_cliente_swap);
        void* datos = malloc(swap->tamanio_bloque_swap);
        extraer_de_buffer(buffer, datos, swap->tamanio_bloque_swap);
        eliminar_buffer(buffer);
        return datos;
    }
    
    log_error(logger, "Error al leer el bloque %d desde SWAP", numero_bloque);
    return NULL;
}

bool mover_segmento_a_swap(t_segmento* segmento) {
    uint32_t bloques_necesarios = (segmento->tamanio + swap->tamanio_bloque_swap - 1) / swap->tamanio_bloque_swap;
    segmento->cantidad_bloques_swap = bloques_necesarios;
    segmento->bloques_swap = malloc(sizeof(uint32_t) * bloques_necesarios);

    void* datos_segmento = pedir_datos_a_memory_stick(segmento->pid, segmento->base, segmento->tamanio);
    
    if (datos_segmento == NULL) {
        free(segmento->bloques_swap);
        segmento->bloques_swap = NULL;
        segmento->cantidad_bloques_swap = 0;
        return false;
    }

    for (uint32_t i = 0; i < bloques_necesarios; i++) {
        uint32_t bloque_asignado = obtener_bloque_libre_swap();

        if (bloque_asignado == UINT32_MAX) {
            // SWAP lleno: no hay lugar para este segmento. Revertimos SOLO
            // los bloques que ya habíamos reservado en ESTE intento (no
            // tocamos nada previo ni el estado real del segmento).
            log_error(logger, "OOM en SWAP: no se pudo mover el segmento %d del PID %d (bloque %d de %d).",
                      segmento->sid, segmento->pid, i, bloques_necesarios);

            for (uint32_t j = 0; j < i; j++) {
                liberar_bloque_swap(segmento->bloques_swap[j]);
            }

            free(datos_segmento);
            free(segmento->bloques_swap);
            segmento->bloques_swap = NULL;
            segmento->cantidad_bloques_swap = 0;
            return false;
        }

        segmento->bloques_swap[i] = bloque_asignado;

        uint32_t bytes_a_copiar = swap->tamanio_bloque_swap;
        uint32_t bytes_restantes = segmento->tamanio - (i * swap->tamanio_bloque_swap);
        if (bytes_restantes < swap->tamanio_bloque_swap) bytes_a_copiar = bytes_restantes;

        void* buffer_temporal = calloc(1, swap->tamanio_bloque_swap);
        memcpy(buffer_temporal, (char*)datos_segmento + (i * swap->tamanio_bloque_swap), bytes_a_copiar);

        enviar_bloque_swap(bloque_asignado, buffer_temporal);
        free(buffer_temporal);
    }

    free(datos_segmento);

    // Solo llegamos acá si TODOS los bloques se asignaron y escribieron bien.
    // Recién ahora es seguro liberar la RAM real y marcar el segmento suspendido.
    marcar_bloque_libre(segmento->pid, segmento->sid);
    consolidar_huecos();
    
    segmento->suspendido = true;
    log_info(logger, "Segmento ID %d movido a SWAP", segmento->sid);
    return true;
}

void restaurar_segmento_desde_swap(t_segmento* segmento) {
    void* datos_segmento = malloc(segmento->tamanio);

    for (uint32_t i = 0; i < segmento->cantidad_bloques_swap; i++) {
        uint32_t numero_bloque = segmento->bloques_swap[i];
        
        void* datos_bloque = pedir_bloque_al_swap(numero_bloque);
        
        uint32_t bytes_a_copiar = swap->tamanio_bloque_swap;
        uint32_t bytes_restantes = segmento->tamanio - (i * swap->tamanio_bloque_swap);
        if (bytes_restantes < swap->tamanio_bloque_swap) {
            bytes_a_copiar = bytes_restantes;
        }

        memcpy((char*)datos_segmento + (i * swap->tamanio_bloque_swap), datos_bloque, bytes_a_copiar);
        
        free(datos_bloque);
        liberar_bloque_swap(numero_bloque); // Devolvemos el bloque al Bitmap
    }

    escribir_datos_en_memory_stick(segmento->base, datos_segmento, segmento->tamanio, segmento->pid);

    free(datos_segmento); 
    free(segmento->bloques_swap);
    segmento->bloques_swap = NULL;
    segmento->suspendido = false;
    
    log_info(logger, "Segmento ID %d restaurado desde SWAP a la base física %d", 
             segmento->sid, segmento->base);
}