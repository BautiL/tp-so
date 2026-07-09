#include <utils/utils.h>
#include <commons/log.h>
#include <commons/string.h>
#include <string.h>
#include "procesos.h"
#include "../logger/logger.h"
#include "../estructuras/estructuras.h"
#include "../segmentos/segmentos.h"
#include "../swap/swap.h"

void liberar_contexto(t_contexto* contexto) {
    if (contexto == NULL) {
        return;
    }

    if (contexto->tabla_segmentos != NULL) {
        dictionary_destroy(contexto->tabla_segmentos);
    }

    free(contexto);
}

void liberar_tabla_segmentos(t_dictionary* tabla_segmentos) {
    if (tabla_segmentos != NULL) {
        dictionary_clean(tabla_segmentos);
    }
}

t_list* obtener_instrucciones(char* path) {
    t_list* instrucciones = list_create();
    FILE* archivo = fopen(path, "r");

    if (archivo == NULL) {
        list_add(instrucciones, strdup("ERROR"));
        return instrucciones;
    }

    char linea[256];

    while (fgets(linea, sizeof(linea), archivo)) {
        linea[strcspn(linea, "\n")] = '\0';
        list_add(instrucciones, strdup(linea));
    }

    fclose(archivo);
    return instrucciones;
}

void registrar_proceso(t_proceso* proceso) {
    char* key = string_itoa(proceso->pid);

    dictionary_put(memoria->procesos, key, proceso);

    free(key);
}

void eliminar_proceso(uint32_t pid) {
    char* key = string_itoa(pid);

    t_proceso* proceso = dictionary_remove(memoria->procesos, key);

    if (proceso == NULL) {
        free(key);
        return;
    }

    liberar_contexto(proceso->contexto);
    free(proceso->instrucciones);

    free(proceso);
    free(key);
}

void agregar_segmento(t_segmento* nuevo_segmento){
    t_proceso* proceso = buscar_proceso(nuevo_segmento->pid);

    char* key = string_itoa(nuevo_segmento->sid);
    dictionary_put(proceso->contexto->tabla_segmentos, key, nuevo_segmento);

}

void actualizar_base_segmento(uint32_t pid, uint32_t id_segmento, uint32_t nueva_base){
    t_proceso* proceso = buscar_proceso(pid);

    if(proceso == NULL)
        return;

    char* key = string_itoa(id_segmento);

    t_segmento* segmento = dictionary_get(proceso->contexto->tabla_segmentos, key);

    free(key);

    if (segmento != NULL) {
        segmento->base = nueva_base;
    }
    
}

t_proceso* buscar_proceso(uint32_t pid) {
    char* key = string_itoa(pid);

    t_proceso* proceso = dictionary_get(memoria->procesos, key);

    free(key);

    return proceso;
}

void crear_proceso(uint32_t pid, int length, char* path){

    t_contexto* contexto = calloc(1, sizeof(t_contexto));
    contexto->pc = 0;
    contexto->ax = 0;
    contexto->bx = 0;
    contexto->cx = 0;
    contexto->dx = 0;
    contexto->eax = 0;
    contexto->ebx = 0;
    contexto->ecx = 0;
    contexto->edx = 0;
    contexto->si = 0;
    contexto->di = 0;
    contexto->tabla_segmentos = dictionary_create();

    t_proceso* proceso = calloc(1, sizeof(t_proceso));
    proceso->pid = pid;
    proceso->path_codigo = path;
    proceso->instrucciones = list_create();
    proceso->contexto = contexto;
    proceso->suspendido = false;
    proceso->instrucciones = obtener_instrucciones(path);

    free(path);
    registrar_proceso(proceso);
}

void finalizar_proceso(uint32_t pid){
    t_proceso* proceso = buscar_proceso(pid);

    t_list* claves = dictionary_keys(proceso->contexto->tabla_segmentos);
    for (int i = 0; i < list_size(claves); i++) {
        char *key = list_get(claves, i);

        eliminar_segmento(pid, atoi(key));
    }

    free(proceso->contexto);
    free(proceso->instrucciones);
    dictionary_remove(memoria->procesos, string_itoa(pid));
    free(proceso);
}


void suspender_proceso(uint32_t pid){
    t_proceso* proceso = buscar_proceso(pid);

    if(proceso == NULL)
        return;

    t_list* claves = dictionary_keys(proceso->contexto->tabla_segmentos);

    for (int i = 0; list_size(claves) != NULL; i++){
        char *key = list_get(claves, i);
        t_segmento* segmento = dictionary_get(proceso->contexto->tabla_segmentos, key);

        mover_segmento_a_swap(segmento);
    }

    proceso->suspendido = true;   
}

void des_suspender_proceso(uint32_t pid){


    //send(scheduler DESUPENCION_OK || DESUPENCION_NO)
}