#ifndef ESTRUCTURAS
#define ESTRUCTURAS

#include<commons/collections/dictionary.h>
#include<commons/collections/list.h>

typedef struct {
    t_dictionary* procesos;
    t_list* segmentos;
    t_list* memory_sticks;
    
    int tamanio_total
} t_kernel_memory;

extern t_kernel_memory* memoria;

void inicializar_estructuras_memoria();
void destruir_estructuras_memoria();

#endif