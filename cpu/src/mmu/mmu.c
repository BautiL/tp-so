#include "mmu.h"
#include <stdio.h>
#include <commons/collections/list.h> // Vital para que C entienda qué es t_list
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
        if (seg->id == id_buscado) { // ¡Comparamos contra el ID real!
            return seg;
        }
    }
    return NULL;
}

// NUEVA FUNCIÓN: Chequeo de seguridad antes de traducir
bool verificar_segmentation_fault(t_direccion_logica_separada dir_logica, uint32_t bytes_a_leer, t_list* tabla_segmentos) {
    
    // 1. Buscamos por ID en lugar de por índice
    t_segmento* segmento = buscar_segmento_por_id(tabla_segmentos, dir_logica.numero_segmento);

    // Si devuelve NULL, el segmento no existe para este proceso
    if (segmento == NULL) {
        log_error(logger, "Segmentation Fault: El segmento %d no existe", dir_logica.numero_segmento);
        return true; 
    }

    // 2. Verificamos que no se pase del tamaño
    if (dir_logica.desplazamiento + bytes_a_leer > segmento->tamanio) {
        log_error(logger, "Segmentation Fault: Overflow en segmento %d", dir_logica.numero_segmento);
        return true;
    }

    return false;
}

// FUNCION ACTUALIZADA: Recibe t_list y usa list_get
uint32_t traducir_a_fisica(t_direccion_logica_separada dir_logica, t_list* tabla_segmentos) {
    
    // 1. Buscamos por ID (Ya sabemos que existe porque pasó el escudo)
    t_segmento* segmento = buscar_segmento_por_id(tabla_segmentos, dir_logica.numero_segmento);
    
    // 2. Extraemos la base real y calculamos
    uint32_t direccion_base = segmento->direccion_base; // o como se llame en tu struct
    uint32_t direccion_fisica_real = direccion_base + dir_logica.desplazamiento;
    
    return direccion_fisica_real;
}