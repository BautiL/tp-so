#ifndef MMU_H_
#define MMU_H_

#include <stdint.h>
#include <stdbool.h>
#include <commons/collections/list.h>
#include "instrucciones/instrucciones.h"

// El struct que devuelve separar_direccion()
typedef struct {
    uint32_t numero_segmento;
    uint32_t desplazamiento;
} t_direccion_logica_separada;

// Firmas
t_direccion_logica_separada separar_direccion(uint32_t dir, uint32_t tam);
bool verificar_segmentation_fault(t_direccion_logica_separada dir_logica, uint32_t bytes_a_leer, t_list* tabla_segmentos);
uint32_t traducir_a_fisica(t_direccion_logica_separada dir_logica, t_list* tabla_segmentos);

#endif