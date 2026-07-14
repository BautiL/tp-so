#ifndef SEGMENTOS
#define SEGMENTOS

#include<commons/collections/list.h>
#include "../estructuras/estructuras.h"

t_bloque_memoria* buscar_hueco_best_fit(uint32_t tamanio_necesario);
t_bloque_memoria* buscar_hueco_worst_fit(uint32_t tamanio_necesario);
t_bloque_memoria* buscar_hueco(int tamanio);
void actualizar_bloques_memoria(t_segmento* nuevo_segmento);
void crear_segmento(uint32_t pid, uint32_t sid, int tamanio);
void eliminar_segmento(uint32_t pid, uint32_t sid);
void actualizar_base_segmento(uint32_t pid, uint32_t sid, uint32_t proxima_base);
void compactar_memoria();
t_segmento* buscar_segmento(uint32_t pid, uint32_t sid);
void consolidar_huecos();

#endif