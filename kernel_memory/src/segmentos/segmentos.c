#include <utils/utils.h>
#include <commons/log.h>
#include <commons/string.h>
#include "segmentos.h"
#include "../logger/logger.h"
#include "../estructuras/estructuras.h"
#include "../procesos/procesos.h"

t_bloque_memoria* buscar_hueco(int tamanio){
    
    char* algoritmo = memoria_config->allocation_strategy;

    if (strcmp(algoritmo, "BEST") == 0)
        return buscar_hueco_best_fit(tamanio);

    if (strcmp(algoritmo, "WORST") == 0)
        return buscar_hueco_worst_fit(tamanio);

    return NULL;
}

t_bloque_memoria* buscar_hueco_best_fit(uint32_t tamanio_necesario){
    t_bloque_memoria* mejor_hueco = NULL;

    for(int i = 0; i < list_size(memoria->bloques_memoria); i++){
        t_bloque_memoria* bloque = list_get(memoria->bloques_memoria, i);

        if(!bloque->libre)
            continue;

        if(bloque->tamanio < tamanio_necesario)
            continue;

        if(mejor_hueco == NULL || bloque->tamanio < mejor_hueco->tamanio){
            mejor_hueco = bloque;
        }
    }

    return mejor_hueco;
}

t_bloque_memoria* buscar_hueco_worst_fit(uint32_t tamanio_necesario){
    t_bloque_memoria* peor_hueco = NULL;

    for(int i = 0; i < list_size(memoria->bloques_memoria); i++){
        t_bloque_memoria* bloque = list_get(memoria->bloques_memoria, i);

        if(!bloque->libre)
            continue;

        if(bloque->tamanio < tamanio_necesario)
            continue;

        if(peor_hueco == NULL || bloque->tamanio > peor_hueco->tamanio){
            peor_hueco = bloque;
        }
    }

    return peor_hueco;
}

void compactar_memoria(){
    op_code respuesta;
    recv(memoria->fd_scheduler, &respuesta, sizeof(op_code), MSG_WAITALL);

    uint32_t proxima_base = 0;

    t_list* nueva_lista = list_create();

    //Reubica todos los bloques ocupados
    for(int i = 0; i < list_size(memoria->bloques_memoria); i++){
        t_bloque_memoria* bloque = list_get(memoria->bloques_memoria, i);

        if(bloque->libre)
            continue;

        bloque->base = proxima_base;

        //TODO
        actualizar_base_segmento(bloque->pid, bloque->sid, proxima_base);

        proxima_base += bloque->tamanio;

        list_add(nueva_lista, bloque);
    }

    //Crea al final un hueco libre
    if(proxima_base < memoria->tamanio_total){
        t_bloque_memoria* hueco = malloc(sizeof(t_bloque_memoria));

        hueco->base = proxima_base;
        hueco->tamanio = memoria->tamanio_total - proxima_base;
        hueco->libre = true;
        hueco->pid = -1;
        hueco->sid = -1;

        list_add(nueva_lista, hueco);
    }

    // Liberar la lista vieja
    list_destroy(memoria->bloques_memoria);

    memoria->bloques_memoria = nueva_lista;

    op_code codigo = COMPACTACION_FINALIZADA;
    send(memoria->fd_scheduler, &codigo, sizeof(op_code), 0);
}

int obtener_indice(uint32_t nueva_base){
    for(int i = 0; i < list_size(memoria->bloques_memoria); i++){
        t_segmento* bloque = list_get(memoria->bloques_memoria, i);

        if(nueva_base < bloque->base)
            return i;
    }

    return list_size(memoria->bloques_memoria);
}

void actualizar_bloques_memoria(t_segmento* nuevo_segmento){
    t_bloque_memoria* nuevo_bloque = malloc(sizeof(t_bloque_memoria));
    nuevo_bloque->libre = false;
    nuevo_bloque->base = nuevo_segmento->base;
    nuevo_bloque->tamanio = nuevo_segmento->tamanio;
    nuevo_bloque->pid = nuevo_segmento->pid;
    nuevo_bloque->sid = nuevo_segmento->sid;

    //actualizo lista de bloques en memoria y huecos libres
    int index = obtener_indice(nuevo_segmento->base);

    list_add_in_index(memoria->bloques_memoria, index, nuevo_bloque);
    t_bloque_memoria* hueco_libre = list_get(memoria->bloques_memoria, index+1);
    hueco_libre->base = hueco_libre->base + nuevo_segmento->tamanio;
};

void crear_segmento(uint32_t pid, uint32_t sid, int tamanio){

    t_segmento* nuevo_segmento = malloc(sizeof(t_segmento));
    nuevo_segmento->pid = pid;
    nuevo_segmento->sid = sid;
    nuevo_segmento->tamanio = tamanio;
    
    t_bloque_memoria* hueco_libre = buscar_hueco(tamanio);

    if (hueco_libre == NULL) {
        op_code codigo = COMPACTACION;
        send(memoria->fd_scheduler, &codigo, sizeof(op_code), 0);
        compactar_memoria();
    } else {
        nuevo_segmento->base = hueco_libre->base;
        actualizar_bloques_memoria(nuevo_segmento);
        //actualizo lista de segmentos del proceso
        agregar_segmento(nuevo_segmento);
    }
    
}

void eliminar_segmento(uint32_t pid, uint32_t sid){
    t_proceso* proceso = buscar_proceso(pid);
    if (proceso == NULL)
        return;   

    char* key = string_itoa(sid);

    marcar_bloque_libre(sid);
    dictionary_remove(proceso->contexto->tabla_segmentos, key);
    
    free(key);
}