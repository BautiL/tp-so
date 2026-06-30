#ifndef PROCESOS
#define PROCESOS

#include <commons/collections/dictionary.h>

//void inicializar_estructuras_memoria();
void obtener_instrucciones(char* path);
void registrar_proceso(t_proceso* proceso;
void eliminar_proceso(uint32_t pid);
t_proceso* buscar_proceso(uint32_t pid);
void crear_proceso(uint32_t pid, char* path);

#endif