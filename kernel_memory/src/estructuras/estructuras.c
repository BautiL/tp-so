#include <utils/utils.h>
#include <commons/log.h>
#include "estructuras.h"
#include "../logger/logger.h"
#include "procesos/procesos.h"

t_kernel_memory* memoria;
t_kernel_memory_config* memoria_config;
t_swap* swap;
sem_t sem_escritura_ms;

void inicializar_estructuras_memoria(t_config* archivo_config){
    memoria = malloc(sizeof(t_kernel_memory));
    swap = malloc(sizeof(t_swap));
    sem_init(&sem_escritura_ms, 0, 0);

    memoria->procesos = dictionary_create();
    memoria->bloques_memoria = list_create();
    memoria->memory_sticks = list_create();
    memoria->tamanio_total = 0;
    memoria->fd_scheduler = -1;
    memoria->lecturas_pendientes = dictionary_create();

    swap->tamanio_bloque_swap = 0;
    swap->tamanio_total_swap = 0;
    swap->cantidad_bloques = 0;

    t_bloque_memoria* bloque_inicial = calloc(1, sizeof(t_bloque_memoria));
    bloque_inicial->base = 0;
    bloque_inicial->tamanio = memoria->tamanio_total;
    bloque_inicial->libre = true; 
    bloque_inicial->pid = -1;
    bloque_inicial->sid = -1;
    list_add(memoria->bloques_memoria, bloque_inicial);

    memoria_config = malloc(sizeof(t_kernel_memory_config));

    memoria_config->log_level = config_get_string_value(archivo_config, "LOG_LEVEL");
    memoria_config->segment_max_size = config_get_int_value(archivo_config, "SEGMENT_MAX_SIZE");
    memoria_config->allocation_strategy = config_get_string_value(archivo_config, "ALLOCATION_STRATEGY");
    memoria_config->instruction_delay = config_get_int_value(archivo_config, "INSTRUCTION_DELAY");
    memoria_config->compaction_delay = config_get_int_value(archivo_config, "COMPACTION_DELAY");
    memoria_config->scripts_basepath = config_get_string_value(archivo_config, "SCRIPTS_BASEPATH");
}

void destruir_proceso_remanente(void* elemento) {
    t_proceso* p = (t_proceso*) elemento;
    
    // Limpiamos las instrucciones
    if(p->instrucciones != NULL) {
        list_destroy_and_destroy_elements(p->instrucciones, free);
    }
    
    // Limpiamos los segmentos del contexto
    if(p->contexto != NULL) {
        if(p->contexto->tabla_segmentos != NULL) {
            dictionary_destroy_and_destroy_elements(p->contexto->tabla_segmentos, free);
        }
        free(p->contexto);
    }
    
    // Liberamos el path
    if(p->path_codigo != NULL) {
        free(p->path_codigo);
    }
    
    free(p);
}

void destruir_estructuras_memoria() {
    // 1. Destruir el semáforo
    sem_destroy(&sem_escritura_ms);

    // 2. Liberar las colecciones internas de 'memoria'
    // (Usamos la función auxiliar destruir_proceso_remanente para limpiar a fondo los PCBs)
    if (memoria->procesos != NULL) {
        dictionary_destroy_and_destroy_elements(memoria->procesos, destruir_proceso_remanente);
    }

    // Esto destruye la lista y le hace free() al 'bloque_inicial' y cualquier otro hueco
    if (memoria->bloques_memoria != NULL) {
        list_destroy_and_destroy_elements(memoria->bloques_memoria, free);
    }

    // Asumiendo que adentro guardas punteros (mallocs) a memory sticks y lecturas
    if (memoria->memory_sticks != NULL) {
        list_destroy_and_destroy_elements(memoria->memory_sticks, free);
    }

    if (memoria->lecturas_pendientes != NULL) {
        dictionary_destroy_and_destroy_elements(memoria->lecturas_pendientes, free);
    }

    // 3. Liberar las estructuras principales instanciadas con malloc
    if (memoria != NULL) {
        free(memoria);
    }

    if (swap != NULL) {
        free(swap);
    }

    if (memoria_config != NULL) {
        free(memoria_config);
    }
}

/*
t_bloque_memoria* actualizar_bloque_memoria(t_bloque_memoria* actualizar_bloque){

}
*/

t_bloque_memoria* crear_bloque_memoria(uint32_t base, uint32_t tamanio){
    t_bloque_memoria* nuevo_bloque = malloc(sizeof(t_bloque_memoria));
    nuevo_bloque->base = base;
    nuevo_bloque->tamanio = tamanio;
    nuevo_bloque->libre = false;
    nuevo_bloque->pid = -1;
    nuevo_bloque->sid = -1;

    return nuevo_bloque;
}

void fusionar_bloques_libres(int indice) {

    t_bloque_memoria* actual = list_get(memoria->bloques_memoria, indice);

    // Fusionar con el bloque anterior
    if (indice > 0) {

        t_bloque_memoria* anterior = list_get(memoria->bloques_memoria, indice - 1);

        if (anterior->libre) {

            anterior->tamanio += actual->tamanio;

            list_remove(memoria->bloques_memoria, indice);

            free(actual);

            actual = anterior;
            indice--;
        }
    }

    // Fusionar con el bloque siguiente
    if (indice < list_size(memoria->bloques_memoria) - 1) {

        t_bloque_memoria* siguiente = list_get(memoria->bloques_memoria, indice + 1);

        if (siguiente->libre) {

            actual->tamanio += siguiente->tamanio;

            list_remove(memoria->bloques_memoria, indice + 1);

            free(siguiente);
        }
    }
}

void marcar_bloque_libre(uint32_t pid, uint32_t sid) {
    bool encontrado = false;
    for (int i = 0; i < list_size(memoria->bloques_memoria); i++) {
        t_bloque_memoria* bloque = list_get(memoria->bloques_memoria, i);
        
        // Buscamos el bloque exacto de ese proceso
        if (bloque->pid == pid && bloque->sid == sid && !bloque->libre) {
            bloque->libre = true;
            bloque->pid = -1;
            bloque->sid = -1;
            encontrado = true;
            log_info(logger, "Bloque liberado: Base %d, Tamaño %d", bloque->base, bloque->tamanio);
            break;
        }
    }
    
    if (!encontrado) {
        log_warning(logger, "No se encontró el bloque para el PID %d y SID %d", pid, sid);
    }
}