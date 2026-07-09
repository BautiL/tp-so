#ifndef PROCESOS
#define PROCESOS

#include <commons/collections/dictionary.h>
#include <commons/collections/list.h>
#include <stdbool.h>
#include <stdint.h>
#include "../estructuras/estructuras.h"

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
    t_dictionary* tabla_segmentos;
} t_contexto;

typedef struct {
    uint32_t pid;
    char* path_codigo;
    t_list* instrucciones;
    t_contexto* contexto;
    bool suspendido;
} t_proceso;

t_list* obtener_instrucciones(char* path);
void registrar_proceso(t_proceso* proceso);
void eliminar_proceso(uint32_t pid);
void agregar_segmento(t_segmento* nuevo_segmento);
t_proceso* buscar_proceso(uint32_t pid);
void crear_proceso(uint32_t pid, int length, char* path);
void finalizar_proceso(uint32_t pid);
void suspender_proceso(uint32_t pid);
void des_suspender_proceso(uint32_t pid);

#endif