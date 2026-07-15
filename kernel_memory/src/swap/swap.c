#include <utils/utils.h>
#include <commons/log.h>
#include <commons/bitarray.h>
#include "../logger/logger.h"
#include "../estructuras/estructuras.h"
#include "../procesos/procesos.h"
#include "swap.h"
#include "memory_stick/memory_stick.h"
#include "segmentos/segmentos.h"

// Variable global para el socket del SWAP
int fd_cliente_swap = -1;

// =======================================================
// INICIALIZACIÓN (Handshake)
// =======================================================
void recibir_info(int socket_swap) {
    fd_cliente_swap = socket_swap;
    
    t_buffer* buffer = recibir_buffer(socket_swap);
    swap->tamanio_total_swap = extraer_uint32_del_buffer(buffer);
    swap->tamanio_bloque_swap = extraer_uint32_del_buffer(buffer);
    eliminar_buffer(buffer);

    // Calculamos la cantidad real de bloques
    uint32_t cantidad_bloques = swap->tamanio_total_swap / swap->tamanio_bloque_swap;
    swap->cantidad_bloques = cantidad_bloques; 

    // Inicializamos el Bitmap (calloc asegura que arranque en 0, es decir, libres)
    size_t bytes_bitmap = (cantidad_bloques / 8) + (cantidad_bloques % 8 != 0 ? 1 : 0);
    void* puntero_bitmap = calloc(1, bytes_bitmap);
    swap->bitmap_swap = bitarray_create_with_mode(puntero_bitmap, bytes_bitmap, MSB_FIRST);

    log_info(logger, "SWAP conectado. Tamaño total: %u bytes | Bloques: %u", 
             swap->tamanio_total_swap, cantidad_bloques);
}

// =======================================================
// ADMINISTRACIÓN DE BLOQUES LIBRES (BITMAP)
// =======================================================
uint32_t obtener_bloque_libre_swap() {
    for (uint32_t i = 0; i < swap->cantidad_bloques; i++) {
        if (!bitarray_test_bit(swap->bitmap_swap, i)) {
            bitarray_set_bit(swap->bitmap_swap, i); // Lo marcamos como ocupado
            return i;
        }
    }
    log_error(logger, "Fallo Crítico: No hay bloques libres en SWAP.");
    return -1; 
}

void liberar_bloque_swap(uint32_t indice_bloque) {
    bitarray_clean_bit(swap->bitmap_swap, indice_bloque);
}

// =======================================================
// COMUNICACIÓN SÍNCRONA CON EL MÓDULO SWAP
// =======================================================
void enviar_bloque_swap(uint32_t numero_bloque, void* datos) {
    t_paquete* paquete = crear_paquete(ESCRITURA_SWAP);
    agregar_a_paquete(paquete, &numero_bloque, sizeof(uint32_t));
    agregar_a_paquete(paquete, datos, swap->tamanio_bloque_swap);
    
    enviar_paquete(paquete, fd_cliente_swap);
    eliminar_paquete(paquete);

    // VITAL: Consumimos el paquete entero para no dejar basura
    op_code codigo = recibir_operacion(fd_cliente_swap);
    
    if (codigo == ESCRITURA_SWAP_OK) {
        t_buffer* buffer_vacio = recibir_buffer(fd_cliente_swap);
        eliminar_buffer(buffer_vacio); // Limpiamos el '0' del socket
    } else {
        log_error(logger, "Error al escribir el bloque %d en SWAP", numero_bloque);
    }
}

void* pedir_bloque_al_swap(uint32_t numero_bloque) {
    t_paquete* paquete = crear_paquete(LECTURA_SWAP);
    agregar_a_paquete(paquete, &numero_bloque, sizeof(uint32_t));
    enviar_paquete(paquete, fd_cliente_swap);
    eliminar_paquete(paquete);

    // Esperamos los datos síncronamente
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

// =======================================================
// LÓGICA DE SUSPENSIÓN (Kernel Memory)
// =======================================================
void mover_segmento_a_swap(t_segmento* segmento) {
    uint32_t bloques_necesarios = (segmento->tamanio + swap->tamanio_bloque_swap - 1) / swap->tamanio_bloque_swap;

    segmento->cantidad_bloques_swap = bloques_necesarios;
    segmento->bloques_swap = malloc(sizeof(uint32_t) * bloques_necesarios);

    // 1. Pedimos TODO el segmento al Memory Stick correspondiente por red
    void* datos_segmento = pedir_datos_a_memory_stick(segmento->pid, segmento->base, segmento->tamanio);
    
    if (datos_segmento == NULL) {
        log_error(logger, "Error: No se pudo traer los datos del segmento ID %d desde el Memory Stick", segmento->sid);
        return;
    }

    for (uint32_t i = 0; i < bloques_necesarios; i++) {
        uint32_t bloque_asignado = obtener_bloque_libre_swap();
        segmento->bloques_swap[i] = bloque_asignado;

        uint32_t bytes_a_copiar = swap->tamanio_bloque_swap;
        uint32_t bytes_restantes = segmento->tamanio - (i * swap->tamanio_bloque_swap);
        if (bytes_restantes < swap->tamanio_bloque_swap) {
            bytes_a_copiar = bytes_restantes;
        }

        void* buffer_temporal = calloc(1, swap->tamanio_bloque_swap);
        
        // 2. Extraemos el pedacito correspondiente del buffer gigante
        // (El cast a char* asegura que la aritmética de punteros avance de a 1 byte)
        memcpy(buffer_temporal, (char*)datos_segmento + (i * swap->tamanio_bloque_swap), bytes_a_copiar);

        enviar_bloque_swap(bloque_asignado, buffer_temporal);
        
        free(buffer_temporal);
    }

    free(datos_segmento); // Liberamos el buffer gigante 

    // 3. Liberamos el espacio físico (tu función óptima) y consolidamos
    marcar_bloque_libre(segmento->pid, segmento->sid);
    consolidar_huecos();
    segmento->suspendido = true;
    
    log_info(logger, "Segmento ID %d movido a SWAP (%d bloques asignados)", 
             segmento->sid, bloques_necesarios);
}

// =======================================================
// LÓGICA DE DES-SUSPENSIÓN (Para cuando el proceso vuelva)
// =======================================================
void restaurar_segmento_desde_swap(t_segmento* segmento) {
    // 1. Armamos un buffer gigante para reconstruir el segmento entero
    void* datos_segmento = malloc(segmento->tamanio);

    for (uint32_t i = 0; i < segmento->cantidad_bloques_swap; i++) {
        uint32_t numero_bloque = segmento->bloques_swap[i];
        
        // Leemos el bloque del archivo SWAP
        void* datos_bloque = pedir_bloque_al_swap(numero_bloque);
        
        uint32_t bytes_a_copiar = swap->tamanio_bloque_swap;
        uint32_t bytes_restantes = segmento->tamanio - (i * swap->tamanio_bloque_swap);
        if (bytes_restantes < swap->tamanio_bloque_swap) {
            bytes_a_copiar = bytes_restantes;
        }

        // 2. Pegamos el pedacito en nuestro buffer gigante
        memcpy((char*)datos_segmento + (i * swap->tamanio_bloque_swap), datos_bloque, bytes_a_copiar);
        
        free(datos_bloque);
        liberar_bloque_swap(numero_bloque); // Devolvemos el bloque al Bitmap
    }

    // 3. Mandamos TODO el segmento reconstruido al Memory Stick por red
    // IMPORTANTE: Para este punto, el Kernel Memory ya le asignó un nuevo hueco 
    // a este segmento con buscar_hueco() y actualizó su ->base.
    escribir_datos_en_memory_stick(segmento->base, datos_segmento, segmento->tamanio);

    // Limpiamos memoria dinámica
    free(datos_segmento); 
    free(segmento->bloques_swap);
    segmento->bloques_swap = NULL;
    segmento->suspendido = false;
    
    log_info(logger, "Segmento ID %d restaurado desde SWAP a la base física %d", 
             segmento->sid, segmento->base);
}