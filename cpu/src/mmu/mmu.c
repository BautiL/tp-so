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

// NUEVA FUNCIÓN: Chequeo de seguridad antes de traducir
bool verificar_segmentation_fault(t_direccion_logica_separada dir_logica, uint32_t bytes_a_leer, t_list* tabla_segmentos) {
    
    // 1. EL ESCUDO: Verificamos que el segmento exista en la lista
    // (Si la lista está vacía, list_size devuelve 0 y esto atrapa el error)
    if (dir_logica.numero_segmento >= list_size(tabla_segmentos)) {
        log_error(logger, "Segmentation Fault: El segmento %d no existe", dir_logica.numero_segmento);
        return true; // (Asumiendo que 'true' significa que SI hubo Segmentation Fault)
    }

    // 2. Ahora sí es 100% seguro usar list_get
    t_segmento* segmento = list_get(tabla_segmentos, dir_logica.numero_segmento);

    // 3. Verificamos que no se pase del tamaño del segmento
    if (dir_logica.desplazamiento + bytes_a_leer > segmento->tamanio) {
        log_error(logger, "Segmentation Fault: Desplazamiento %d + bytes a leer %d excede tamaño del segmento %d", 
                  dir_logica.desplazamiento, bytes_a_leer, segmento->tamanio);
        log_error(logger, "Segmentation Fault: Overflow en segmento %d", dir_logica.numero_segmento);
        return true;
    }

    return false; // Todo legal, no hay fault
}

// FUNCION ACTUALIZADA: Recibe t_list y usa list_get
uint32_t traducir_a_fisica(t_direccion_logica_separada dir_logica, t_list* tabla_segmentos) {
    
    // 1. Buscamos el struct del segmento en la lista dinámica usando su índice
    t_segmento* segmento = list_get(tabla_segmentos, dir_logica.numero_segmento);
    
    // 2. Extraemos la base real
    uint32_t direccion_base = segmento->direccion_base;
    
    // 3. Calculamos la física
    uint32_t direccion_fisica_real = direccion_base + dir_logica.desplazamiento;
    
    return direccion_fisica_real;
}