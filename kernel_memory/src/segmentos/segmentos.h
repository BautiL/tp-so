#ifndef SEGMENTOS
#define SEGMENTOS

#include<commons/collections/list.h>

//void inicializar_estructuras_memoria()
//void obtener_instrucciones(char* path);
void crear_segmento(uint32_t pid, uint32_t sid, int tamaño);
//void registrar_segmento(uint32_t pid, uint32_t sid, int tamaño);
//void buscar_segmento(uint32_t pid, uint32_t sid, int tamaño);
//void eliminar_segmento(uint32_t pid, uint32_t sid, int tamaño);

extern t_list* segmentos;

#endif