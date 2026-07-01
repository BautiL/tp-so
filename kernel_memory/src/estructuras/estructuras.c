#include <utils/utils.h>
#include <commons/log.h>
#include "estructuras.h"
#include "../logger/logger.h"

t_kernel_memory* memoria;

void inicializar_estructuras_memoria(){
    memoria = malloc(sizeof(t_kernel_memory));

    memoria->procesos = dictionary_create();
    memoria->bloques_memoria = list_create();
    memoria->memory_sticks = list_create();
    memoria->tamanio_total = 0;
    memoria->huecos_libres = list_create();
    //REVISAR
    t_bloque_memoria* bloque_inicial = malloc(sizeof(t_bloque_memoria));
    bloque_inicial->base = 0;
    bloque_inicial->tamanio = memoria->tamanio_total;
    list_add(memoria->huecos_libres, bloque_inicial);
}

void destruir_estructuras_memoria(){
    //TODO
    free(memoria);
}

t_bloque_memoria* actualizar_bloque_memoria(t_bloque_memoria* actualizar_bloque){

}

t_bloque_memoria* crear_bloque_memoria(uint32_t base, uint32_t tamanio){
    t_bloque_memoria* nuevo_bloque = malloc(sizeof(t_bloque_memoria));
    nuevo_bloque->base = base;
    nuevo_bloque->tamanio = tamanio;
    nuevo_bloque->libre = false;
    nuevo_bloque->pid = NULL;
    nuevo_bloque->sid = NULL;
}

void compactar_bloques_memoria(t_bloque_memoria* primer_bloque, t_bloque_memoria* segundo_bloque){

};