#include "mmu.h"
#include <stdio.h>
#include <commons/collections/list.h>
#include <commons/log.h>
#include "cpu.h"

t_direccion_logica_separada separar_direccion(uint32_t dir, uint32_t tam) {
    t_direccion_logica_separada dir_split; 
    
    dir_split.numero_segmento = dir / tam;
    dir_split.desplazamiento = dir % tam;
    
    return dir_split;
}

t_segmento* buscar_segmento_por_id(t_list* tabla, uint32_t id_buscado) {
    for (int i = 0; i < list_size(tabla); i++) {
        t_segmento* seg = list_get(tabla, i);
        if (seg->id == id_buscado) {
            return seg;
        }
    }
    return NULL;
}

bool verificar_segmentation_fault(t_direccion_logica_separada dir_logica, uint32_t bytes_a_leer, t_list* tabla_segmentos) {
    t_segmento* segmento = buscar_segmento_por_id(tabla_segmentos, dir_logica.numero_segmento);

    if (segmento == NULL) {
        log_error(logger, "Segmentation Fault: El segmento %d no existe", dir_logica.numero_segmento);
        return true; 
    }

    if (dir_logica.desplazamiento + bytes_a_leer > segmento->tamanio) {
        log_error(logger, "Segmentation Fault: Overflow en segmento %d", dir_logica.numero_segmento);
        return true;
    }

    return false;
}

uint32_t traducir_a_fisica(t_direccion_logica_separada dir_logica, t_list* tabla_segmentos) {
    
    t_segmento* segmento = buscar_segmento_por_id(tabla_segmentos, dir_logica.numero_segmento);
    
    uint32_t direccion_base = segmento->direccion_base;
    uint32_t direccion_fisica_real = direccion_base + dir_logica.desplazamiento;
    
    return direccion_fisica_real;
}