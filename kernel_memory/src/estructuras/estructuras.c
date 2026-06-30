#include <utils/utils.h>
#include <commons/log.h>
#include "estructuras.h"
#include "../logger/logger.h"

t_kernel_memory* memoria;

void inicializar_estructuras_memoria(){
    memoria = malloc(sizeof(t_kernel_memory));

    memoria->procesos = dictionary_create();
    memoria->segmentos = list_create();
    memoria->memory_sticks = list_create();
}

void destruir_estructuras_memoria(){
    //TODO
}