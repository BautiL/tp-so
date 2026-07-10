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

void crear_proceso(uint32_t pid, int length, char* path) {
    char* path_real;

    // 1. Limpiamos basura invisible (\n, \r de Windows, espacios)
    string_trim(&path);

    // 2. Evaluamos qué tipo de ruta nos mandaron
    if (string_starts_with(path, "/")) {
        // Es una ruta absoluta (Ej: el PID 0 inicial)
        path_real = strdup(path);
    } else {
        // Es un nombre corto (Ej: el PID 1 desde INIT_PROC)
        char* path_base = memoria_config->scripts_basepath; 
        path_real = string_from_format("%s/%s", path_base, path);
    }

    log_info(logger, "DEBUG RUTAS: Creando PID: %d - Abriendo archivo en: [%s]", pid, path_real);

    // 3. Creamos las estructuras administrativas
    t_proceso* proceso = calloc(1, sizeof(t_proceso));
    t_contexto* contexto = calloc(1, sizeof(t_contexto));
    
    // ¡VITAL! Inicializamos el diccionario para evitar segfaults en el EXIT
    contexto->tabla_segmentos = dictionary_create();

    proceso->pid = pid;
    proceso->path_codigo = path; 
    proceso->contexto = contexto;
    proceso->suspendido = false;
    
    // 4. ¡PASAMOS EL PATH_REAL PARA QUE ENCUENTRE EL ARCHIVO!
    proceso->instrucciones = obtener_instrucciones(path_real);

    // 5. Limpieza y registro final
    free(path_real); 
    registrar_proceso(proceso);
}

void finalizar_proceso(uint32_t pid){
    t_proceso* proceso = buscar_proceso(pid);
    
    if(proceso == NULL) {
        log_error(logger, "Error: Se intento finalizar el PID %d pero no existe.", pid);
        return;
    }

    // 1. Limpieza de segmentos
    t_list* claves = dictionary_keys(proceso->contexto->tabla_segmentos);
    for (int i = 0; i < list_size(claves); i++) {
        char *key = list_get(claves, i);
        eliminar_segmento(pid, atoi(key));
    }
    // ¡Destruimos la lista de claves que nos devolvió dictionary_keys!
    list_destroy(claves); 
    
    // ¡Destruimos el diccionario de segmentos del contexto!
    dictionary_destroy(proceso->contexto->tabla_segmentos);

    // 2. Liberar estructuras internas del proceso
    free(proceso->contexto);
    
    // ¡DESTRUCCIÓN SEGURA DE LA LISTA DE INSTRUCCIONES!
    // Esto borra la lista Y le hace un free() interno a cada string (instrucción)
    list_destroy_and_destroy_elements(proceso->instrucciones, free);

    // Liberamos el path que habíamos guardado al crear el proceso
    free(proceso->path_codigo);

    // 3. Remover del diccionario de forma segura (sin fugas de itoa)
    char* pid_str = string_itoa(pid);
    dictionary_remove(memoria->procesos, pid_str);
    free(pid_str); // ¡Liberamos el texto que generó itoa!

    // 4. Finalmente, liberar el struct principal
    free(proceso);
    
    log_info(logger, "PID %d finalizado y purgado de la Memoria correctamente.", pid);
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