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
        // Hacemos una copia independiente para que el free() del final sea seguro
        path_real = string_duplicate(path); 
    } else {
        log_info(logger, "DEBUG RUTAS: Path antes de string format: [%s]", path);
        char* path_base = memoria_config->scripts_basepath; 
        path_real = string_from_format("%s/%s", path_base, path);
    }

    log_info(logger, "DEBUG RUTAS: Creando PID: %d - Abriendo archivo en: [%s]", pid, path_real);

    t_proceso* proceso = calloc(1, sizeof(t_proceso));
    t_contexto* contexto = calloc(1, sizeof(t_contexto));
    
    contexto->tabla_segmentos = dictionary_create();

    proceso->pid = pid;
    
    // El struct proceso se adueña del string 'path' original ya trimeado
    proceso->path_codigo = path; 
    
    proceso->contexto = contexto;
    proceso->suspendido = false;
    
    proceso->instrucciones = obtener_instrucciones(path_real);

    // Como path_real ahora siempre es una asignación nueva (duplicate o format),
    // este free es 100% seguro y no te va a borrar 'path'.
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

    // Condición clásica: i < tamaño de la lista
    for (int i = 0; i < list_size(claves); i++){
        char *key = list_get(claves, i);
        t_segmento* segmento = dictionary_get(proceso->contexto->tabla_segmentos, key);

        log_info(logger, "DEBUG: A punto de mandar a SWAP el segmento %d...", segmento->sid);
        mover_segmento_a_swap(segmento);
        log_info(logger, "DEBUG: SWAP confirmó el guardado del segmento %d!", segmento->sid);
    }

    // Limpiamos la lista auxiliar que nos creó dictionary_keys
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

    // 1. Extraemos todos los valores (los t_segmento*) a una lista temporal
    t_list* lista_segmentos = dictionary_elements(proceso->contexto->tabla_segmentos);

    // 2. Iteramos la lista de la forma clásica
    for (int i = 0; i < list_size(lista_segmentos); i++) {
        
        t_segmento* segmento = (t_segmento*) list_get(lista_segmentos, i);

        // Solo restauramos los que están en disco
        if (segmento->suspendido) {
            
            // Buscamos un hueco nuevo con Best/Worst Fit
            t_bloque_memoria* hueco_libre = buscar_hueco(segmento->tamanio);

            // Si no hay hueco, intentamos compactar
            if (hueco_libre == NULL) {
                log_info(logger, "No hay hueco continuo para restaurar segmento %d del PID %d. Solicitando compactación.", 
                         segmento->sid, pid);
                
                op_code codigo = COMPACTACION;
                t_paquete* p_compactacion = crear_paquete(codigo);
                agregar_a_paquete(p_compactacion, &pid, sizeof(int));
                enviar_paquete(p_compactacion, memoria->fd_scheduler);
                eliminar_paquete(p_compactacion);
                compactar_memoria(); // Esto pausa hasta que se compacta y avisa al scheduler

                // Volvemos a buscar después de haber juntado todos los huecos libres
                hueco_libre = buscar_hueco(segmento->tamanio);

                // Si AÚN no hay hueco, significa que nos quedamos sin RAM (Out of Memory)
                if (hueco_libre == NULL) {
                    log_error(logger, "Out of Memory (OOM): No hay memoria total suficiente para des-suspender PID %d", pid);
                    
                    op_code respuesta_error = DESUSPENSION_NO;
                    send(memoria->fd_scheduler, &respuesta_error, sizeof(op_code), 0);
                    
                    // IMPORTANTE: Liberamos la lista temporal antes del return
                    list_destroy(lista_segmentos);
                    return; 
                }
            }

            // Asignamos la nueva base física al segmento
            segmento->base = hueco_libre->base;

            // Actualizamos tu lista administrativa
            actualizar_bloques_memoria(segmento);

            // Traemos los datos físicos desde el archivo SWAP a los Memory Sticks
            restaurar_segmento_desde_swap(segmento);

            t_paquete* p_ok = crear_paquete(DESUSPENSION_OK);
            agregar_a_paquete(p_ok, &pid, sizeof(uint32_t));
            enviar_paquete(p_ok, memoria->fd_scheduler); // o tu variable de socket
            eliminar_paquete(p_ok);
        }
    }
    
    // 3. Destruimos la lista temporal al terminar.
    // OJO: Usar solo list_destroy(). NO usar list_destroy_and_destroy_elements() 
    // porque los segmentos reales siguen viviendo adentro del diccionario.
    list_destroy(lista_segmentos);

    // Si el while termina, todos los segmentos se restauraron con éxito
    log_info(logger, "Proceso PID %d des-suspendido exitosamente.", pid);
    t_paquete* p_ok = crear_paquete(DESUSPENSION_OK);
    agregar_a_paquete(p_ok, &pid, sizeof(uint32_t));
    enviar_paquete(p_ok, memoria->fd_scheduler);
    eliminar_paquete(p_ok);
}