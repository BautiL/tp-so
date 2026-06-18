#include "mmu.h"
#include <stdio.h>
#include <commons/collections/list.h> // Vital para que C entienda qué es t_list

t_direccion_logica_separada separar_direccion(uint32_t dir, uint32_t tam) {
    t_direccion_logica_separada dir_split; 
    
    dir_split.numero_segmento = dir / tam;
    dir_split.desplazamiento = dir % tam;
    
    return dir_split;
}

// NUEVA FUNCIÓN: Chequeo de seguridad antes de traducir
bool verificar_segmentation_fault(t_direccion_logica_separada dir_logica, uint32_t bytes_a_leer, t_list* tabla_segmentos) {
    
    // Obtenemos el segmento de la lista dinámica
    t_segmento* segmento = list_get(tabla_segmentos, dir_logica.numero_segmento);
    
    // Chequeo 1: ¿El segmento existe? (Por si pide el segmento 5 y solo hay 2)
    if (segmento == NULL) {
        return true; // SEG_FAULT
    }
    
    // Chequeo 2: Regla estricta del enunciado (desplazamiento + tamaño a leer)
    if ((dir_logica.desplazamiento + bytes_a_leer) > segmento->tamanio) {
        return true; // SEG_FAULT
    }
    
    return false; // Todo OK, es seguro leer/escribir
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