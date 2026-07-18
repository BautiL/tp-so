#include <utils/utils.h>
#include <commons/log.h>
#include <commons/string.h>
#include <commons/collections/dictionary.h>
#include <string.h>
#include "procesos.h"
#include "../logger/logger.h"
#include "estructuras/estructuras.h"
#include "segmentos/segmentos.h"
#include "swap/swap.h"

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
    free(key);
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

    string_trim(&path);

    if (string_starts_with(path, "/")) {
        path_real = string_duplicate(path); 
    } else {
        //log_info(logger, "DEBUG RUTAS: Path antes de string format: [%s]", path);
        char* path_base = memoria_config->scripts_basepath; 
        path_real = string_from_format("%s/%s", path_base, path);
    }

    //log_info(logger, "DEBUG RUTAS: Creando PID: %d - Abriendo archivo en: [%s]", pid, path_real);

    t_proceso* proceso = calloc(1, sizeof(t_proceso));
    t_contexto* contexto = calloc(1, sizeof(t_contexto));
    
    contexto->tabla_segmentos = dictionary_create();

    proceso->pid = pid;
    
    proceso->path_codigo = path; 
    
    proceso->contexto = contexto;
    proceso->suspendido = false;
    
    proceso->instrucciones = obtener_instrucciones(path_real);

    free(path_real);
    
    registrar_proceso(proceso);
}

void finalizar_proceso(uint32_t pid){
    t_proceso* proceso = buscar_proceso(pid);
    
    if(proceso == NULL) {
        log_error(logger, "Error: Se intento finalizar el PID %d pero no existe.", pid);
        return;
    }

    t_list* claves = dictionary_keys(proceso->contexto->tabla_segmentos);
    for (int i = 0; i < list_size(claves); i++) {
        char *key = list_get(claves, i);
        eliminar_segmento(pid, atoi(key));
    }

    list_destroy(claves); 
    
    dictionary_destroy(proceso->contexto->tabla_segmentos);

    free(proceso->contexto);
    
    list_destroy_and_destroy_elements(proceso->instrucciones, free);

    free(proceso->path_codigo);

    char* pid_str = string_itoa(pid);
    dictionary_remove(memoria->procesos, pid_str);
    free(pid_str);

    free(proceso);
    
    log_info(logger, "PID %d finalizado y purgado de la Memoria correctamente.", pid);
}


void suspender_proceso(uint32_t pid){
    t_proceso* proceso = buscar_proceso(pid);

    if(proceso == NULL)
        return;

    t_list* claves = dictionary_keys(proceso->contexto->tabla_segmentos);

    for (int i = 0; i < list_size(claves); i++){
        char *key = list_get(claves, i);
        t_segmento* segmento = dictionary_get(proceso->contexto->tabla_segmentos, key);

        //log_info(logger, "DEBUG: A punto de mandar a SWAP el segmento %d...", segmento->sid);
        mover_segmento_a_swap(segmento);
        //log_info(logger, "DEBUG: SWAP confirmó el guardado del segmento %d!", segmento->sid);
    }

    list_destroy(claves); 

    proceso->suspendido = true;   
}

void des_suspender_proceso(uint32_t pid) {
    t_proceso* proceso = buscar_proceso(pid);
    
    if (proceso == NULL) {
        log_error(logger, "Error: Se intentó des-suspender un proceso que no existe (PID: %d)", pid);
        op_code respuesta = DESUSPENSION_NO;
        send(memoria->fd_scheduler, &respuesta, sizeof(op_code), 0);
        return;
    }

    t_list* lista_segmentos = dictionary_elements(proceso->contexto->tabla_segmentos);

    for (int i = 0; i < list_size(lista_segmentos); i++) {
        
        t_segmento* segmento = (t_segmento*) list_get(lista_segmentos, i);

        if (segmento->suspendido) {
            
            t_bloque_memoria* hueco_libre = buscar_hueco(segmento->tamanio);

            // si no hay hueco intentamos compactar
            if (hueco_libre == NULL) {
                log_info(logger, "No hay hueco continuo para restaurar segmento %d del PID %d. Solicitando compactación.", 
                         segmento->sid, pid);
                
                op_code codigo = COMPACTACION;
                t_paquete* p_compactacion = crear_paquete(codigo);
                agregar_a_paquete(p_compactacion, &pid, sizeof(int));
                enviar_paquete(p_compactacion, memoria->fd_scheduler);
                eliminar_paquete(p_compactacion);
                compactar_memoria();

                // volvemos a buscar después de haber juntado todos los huecos libres
                hueco_libre = buscar_hueco(segmento->tamanio);

                // si no hay hueco nos quedamos sin ram
                if (hueco_libre == NULL) {
                    log_error(logger, "Out of Memory (OOM): No hay memoria total suficiente para des-suspender PID %d", pid);
                    
                    op_code respuesta_error = DESUSPENSION_NO;
                    send(memoria->fd_scheduler, &respuesta_error, sizeof(op_code), 0);
                    
                    list_destroy(lista_segmentos);
                    return; 
                }
            }

            segmento->base = hueco_libre->base;

            actualizar_bloques_memoria(segmento);

            restaurar_segmento_desde_swap(segmento);

            t_paquete* p_ok = crear_paquete(DESUSPENSION_OK);
            agregar_a_paquete(p_ok, &pid, sizeof(uint32_t));
            enviar_paquete(p_ok, memoria->fd_scheduler);
            eliminar_paquete(p_ok);
        }
    }
    
    list_destroy(lista_segmentos);

    log_info(logger, "Proceso PID %d des-suspendido exitosamente.", pid);
    t_paquete* p_ok = crear_paquete(DESUSPENSION_OK);
    agregar_a_paquete(p_ok, &pid, sizeof(uint32_t));
    enviar_paquete(p_ok, memoria->fd_scheduler);
    eliminar_paquete(p_ok);
}