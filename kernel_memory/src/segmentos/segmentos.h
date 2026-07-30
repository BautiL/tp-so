#ifndef SEGMENTOS
#define SEGMENTOS

#include<commons/collections/list.h>
#include "../estructuras/estructuras.h"
#include <stdbool.h>
#include <procesos/procesos.h>

t_bloque_memoria* buscar_hueco_best_fit(uint32_t tamanio_necesario);
t_bloque_memoria* buscar_hueco_worst_fit(uint32_t tamanio_necesario);
t_bloque_memoria* buscar_hueco(int tamanio);
void actualizar_bloques_memoria(t_segmento* nuevo_segmento);
void crear_segmento(uint32_t pid, uint32_t sid, int tamanio);
void eliminar_segmento(uint32_t pid, uint32_t sid);
void actualizar_base_segmento(uint32_t pid, uint32_t sid, uint32_t proxima_base);
void compactar_memoria();
t_segmento* buscar_segmento(uint32_t pid, uint32_t sid);
bool asegurar_segmento_en_ram(t_segmento* segmento, uint32_t pid);
bool traducir_direccion_logica(uint32_t pid, uint32_t direccion_logica, uint32_t bytes_a_operar, uint32_t* direccion_fisica_resultado);
void consolidar_huecos();
bool puede_desuspenderse_sin_compactar(t_proceso* proceso);

#endif