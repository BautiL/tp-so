#include <utils/utils.h>
#include <commons/log.h>
#include "../logger/logger.h"
#include "../estructuras/estructuras.h"
#include "../procesos/procesos.h"

void recibir_info(int socket_swap){
    t_buffer* buffer = recibir_buffer(socket_swap);
    swap->tamanio_total_swap = extraer_uint32_del_buffer(buffer);
    swap->tamanio_bloque_swap = extraer_uint32_del_buffer(buffer);
    swap->tamanio_bloque_swap = swap->tamanio_total_swap / swap->tamanio_bloque_swap;

    eliminar_buffer(buffer);
}

//TODO
void enviar_bloque_swap(){

}

//REVISAR
void mover_segmento_a_swap(t_segmento* segmento){
/*
    uint32_t bloques = (segmento->tamanio + swap->tamanio_bloque_swap - 1) / swap->tamanio_bloque_swap;

    segmento->cantidad_bloques_swap = bloques;

    segmento->bloques_swap = malloc(sizeof(uint32_t) * bloques);

    void* origen = memoria_principal + segmento->base;

    for(uint32_t i = 0; i < bloques; i++) {
        uint32_t bloque = obtener_bloque_libre();

        segmento->bloques_swap[i] = bloque;

        bitarray_set_bit(swap->bitmap_swap, bloque);

        enviar_bloque_swap( bloque, origen + i * swap->tamanio_bloque_swap, min(swap->tamanio_bloque_swap, segmento->tamanio - i * swap->tamanio_bloque_swap));
    }

    liberar_segmento(segmento);

    segmento->suspendido = true;
*/
}

void mover_a_kernel(int socket_swap){

}

void atender_swap(int socket_swap){
    while (1) {

        op_code codigo;

        int bytes = recv(socket_swap, &codigo, sizeof(op_code), MSG_WAITALL);

        if (bytes <= 0) {
            log_warning(logger, "CPU desconectada.");
            close(socket_swap);
            return;
        }

        switch(codigo) {

            case INFO_SWAP: {
                recibir_info(socket_swap);
                break;
            }

            case ESCRITURA_SWAP_OK: {

            }

            case LECTURA_SWAP_OK: {

            }

            default: {
                log_warning(logger, "Opcode desconocido.");
                break;
            }
        }
    }
}