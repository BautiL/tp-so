#ifndef ESTRUCTURAS
#define ESTRUCTURAS

#include<commons/collections/dictionary.h>
#include<commons/collections/list.h>

typedef struct {
    t_dictionary* procesos;
    t_list* bloques_memoria;
    t_list* memory_sticks;
    
    int tamanio_total;
} t_kernel_memory;

typedef struct {
    uint32_t pid;
    char* path;
    t_list* instrucciones;
    t_contexto* contexto;

    bool suspendido;
} t_proceso;

typedef struct {
    uint32_t pc;
    uint32_t ax;
    uint32_t bx;
    uint32_t cx;
    uint32_t dx;
    uint32_t eax;
    uint32_t ebx;
    uint32_t ecx;
    uint32_t edx;
    uint32_t si;
    uint32_t di;

    t_list* segmentos;
} t_contexto;

typedef struct {
    uint32_t sid;
    uint32_t pid;
    uint32_t base;
    uint32_t tamanio;

} t_segmento;

typedef struct {
    bool libre;
    uint32_t base;
    uint32_t tamanio;
    uint32_t pid;
    uint32_t sid;
} t_bloque_memoria;

typedef struct {
    uint32_t base;
    uint32_t limite;
    uint32_t tamanio;
} t_memory_stick;


/*
typedef struct {
    uint32_t base;
    uint32_t tamanio;

} t_hueco_libre;
*/

extern t_kernel_memory* memoria;

void inicializar_estructuras_memoria();
void destruir_estructuras_memoria();

#endif