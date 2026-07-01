#ifndef PROCESOS
#define PROCESOS

#include <commons/collections/dictionary.h>

void obtener_instrucciones(char* path);
void registrar_proceso(t_proceso* proceso;
void eliminar_proceso(uint32_t pid);
void agregar_segmento(uint32_t pid, t_segmento* nuevo_segmento);
t_proceso* buscar_proceso(uint32_t pid);
void crear_proceso(int scheduler);

#endif