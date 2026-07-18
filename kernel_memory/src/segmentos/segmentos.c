#include <utils/utils.h>
#include <commons/log.h>
#include <commons/string.h>
#include "segmentos.h"
#include "../logger/logger.h"
#include "../estructuras/estructuras.h"
#include "../procesos/procesos.h"
#include "memory_stick/memory_stick.h"
#include "../swap/swap.h"

t_bloque_memoria* buscar_hueco(int tamanio){
    
    char* algoritmo = memoria_config->allocation_strategy;

    log_info(logger, "Buscando hueco de tamaño %d usando algoritmo %s", tamanio, algoritmo);

    if (strcmp(algoritmo, "BEST") == 0) return buscar_hueco_best_fit(tamanio);

    if (strcmp(algoritmo, "WORST") == 0) return buscar_hueco_worst_fit(tamanio);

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

    log_info(logger, "Mejor hueco encontrado: Base=%d, Tamaño=%d", mejor_hueco ? mejor_hueco->base : -1, mejor_hueco ? mejor_hueco->tamanio : -1);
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

void compactar_memoria() {
    op_code respuesta;
    // Esperamos que el Scheduler nos confirme que ya desalojó todas las CPUs
    recv(memoria->fd_scheduler, &respuesta, sizeof(op_code), MSG_WAITALL);

    uint32_t proxima_base = 0;
    t_list* nueva_lista = list_create();

    // Reubicamos todos los bloques ocupados
    for(int i = 0; i < list_size(memoria->bloques_memoria); i++){
        t_bloque_memoria* bloque = list_get(memoria->bloques_memoria, i);

        if(bloque->libre)
            continue;

        // --- MAGIA FÍSICA: Movimiento de bytes reales ---
        // Solo hacemos el movimiento si la base realmente va a cambiar
        // (el primer bloque de la memoria, por ejemplo, capaz no se mueve)
        if (bloque->base != proxima_base) {
            
            // 1. Leemos los datos desde su Memory Stick actual
            void* datos_segmento = pedir_datos_a_memory_stick(bloque->pid, bloque->base, bloque->tamanio);
            
            if (datos_segmento != NULL) {
                // 2. Los escribimos en su nuevo destino (proxima_base)
                escribir_datos_en_memory_stick(proxima_base, datos_segmento, bloque->tamanio);
                
                // 3. Liberamos el buffer temporal
                free(datos_segmento);
            } else {
                log_error(logger, "Fallo al leer el segmento %d del PID %d durante compactación.", 
                          bloque->sid, bloque->pid);
            }
        }
        // ------------------------------------------------

        // Actualizamos la metadata administrativa (nuestra lista)
        bloque->base = proxima_base;

        // Actualizamos la tabla de segmentos adentro del contexto del Proceso
        actualizar_base_segmento(bloque->pid, bloque->sid, proxima_base);

        proxima_base += bloque->tamanio;

        list_add(nueva_lista, bloque);
    }

    // Crea al final un único hueco libre gigante con todo el espacio que sobró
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

    log_info(logger, "Compactación finalizada. Nueva base libre arranca en: %d", proxima_base);

    // Le avisamos al Scheduler que ya puede volver a planificar
    op_code codigo = COMPACTACION_FINALIZADA;
    send(memoria->fd_scheduler, &codigo, sizeof(op_code), 0);
}

int obtener_indice(uint32_t nueva_base){
    for(int i = 0; i < list_size(memoria->bloques_memoria); i++){
        // ¡Cambiamos t_segmento* por t_bloque_memoria*!
        t_bloque_memoria* bloque = list_get(memoria->bloques_memoria, i);

        if(nueva_base < bloque->base)
            return i;
    }
    return list_size(memoria->bloques_memoria);
}

void actualizar_bloques_memoria(t_segmento* nuevo_segmento) {
    int index_hueco = -1;
    t_bloque_memoria* hueco = NULL;

    // 1. Buscamos el hueco exacto (sin depender de funciones externas)
    for(int i = 0; i < list_size(memoria->bloques_memoria); i++) {
        t_bloque_memoria* b = list_get(memoria->bloques_memoria, i);
        if (b->libre && b->base == nuevo_segmento->base && b->tamanio >= nuevo_segmento->tamanio) {
            index_hueco = i;
            hueco = b;
            break;
        }
    }

    if (hueco == NULL) {
        log_error(logger, "CRÍTICO: No se encontró un hueco válido en base %d", nuevo_segmento->base);
        return;
    }

    // Calculamos cuánto espacio va a sobrar ANTES de modificar nada
    int espacio_sobrante = hueco->tamanio - nuevo_segmento->tamanio;

    // 2. Transformamos el hueco actual en el bloque ocupado (reutilizamos el nodo)
    hueco->libre = false;
    hueco->tamanio = nuevo_segmento->tamanio;
    hueco->pid = nuevo_segmento->pid;
    hueco->sid = nuevo_segmento->sid;

    // 3. Si sobró espacio, creamos un hueco nuevo para ese resto y lo insertamos adelante
    if (espacio_sobrante > 0) {
        t_bloque_memoria* nuevo_hueco = calloc(1, sizeof(t_bloque_memoria)); // Limpio con calloc
        nuevo_hueco->base = hueco->base + hueco->tamanio;
        nuevo_hueco->tamanio = espacio_sobrante;
        nuevo_hueco->libre = true;
        nuevo_hueco->pid = -1;
        nuevo_hueco->sid = -1;

        list_add_in_index(memoria->bloques_memoria, index_hueco + 1, nuevo_hueco);
    }
}

void crear_segmento(uint32_t pid, uint32_t sid, int tamanio) {
    t_segmento* nuevo_segmento = malloc(sizeof(t_segmento));
    nuevo_segmento->pid = pid;
    nuevo_segmento->sid = sid;
    nuevo_segmento->tamanio = tamanio;
    nuevo_segmento->suspendido = false;
    
    t_bloque_memoria* hueco_libre = buscar_hueco(tamanio);

    if (hueco_libre == NULL) {
        log_info(logger, "No hay hueco continuo. Solicitando compactación a Scheduler...");
        
        op_code codigo = COMPACTACION;
        t_paquete* p_compactacion = crear_paquete(codigo);
        agregar_a_paquete(p_compactacion, &pid, sizeof(int));
        enviar_paquete(p_compactacion, memoria->fd_scheduler);
        eliminar_paquete(p_compactacion);
        compactar_memoria(); // Esto pausa y hace el ida y vuelta con el Scheduler
        
        // ¡AHORA SÍ! La compactación terminó. Volvemos a buscar:
        hueco_libre = buscar_hueco(tamanio);
        
        // 1. EL CHEQUEO OOM: ¿Qué pasa si ni compactando hay lugar?
        if (hueco_libre == NULL) {
            log_error(logger, "Out of Memory (OOM) real para el PID %d. No se pudo crear el segmento.", pid);
            
            // Liberamos la estructura para no tener fugas de memoria (Memory Leaks)
            free(nuevo_segmento); 
            
            // Le avisamos al Scheduler que aborte la misión
            op_code respuesta_error = CREACION_NO; // Usá el OpCode que tengas en tu enum
            t_paquete* a_enviar = crear_paquete(respuesta_error);
            agregar_a_paquete(a_enviar, &pid, sizeof(int));
            enviar_paquete(a_enviar, memoria->fd_scheduler);
            eliminar_paquete(a_enviar);
            return; // Cortamos la ejecución de la función acá
        }
    } 
    
    // 2. ASIGNACIÓN
    nuevo_segmento->base = hueco_libre->base;
    actualizar_bloques_memoria(nuevo_segmento);
    agregar_segmento(nuevo_segmento);
    
    // 3. ¡EL MENSAJE PERDIDO! Le confirmamos el éxito al Scheduler
    log_info(logger, "Segmento ID %d creado en base %d para PID %d", sid, nuevo_segmento->base, pid);
    op_code respuesta_ok = CREACION_OK; // Usá el OpCode que tengas en tu enum
    t_paquete* a_enviar = crear_paquete(respuesta_ok);
    agregar_a_paquete(a_enviar, &pid, sizeof(int));
    enviar_paquete(a_enviar, memoria->fd_scheduler);
    eliminar_paquete(a_enviar);
}

void consolidar_huecos() {
    bool hubo_cambios = true;
    
    while(hubo_cambios) {
        hubo_cambios = false;
        
        for(int i = 0; i < list_size(memoria->bloques_memoria) - 1; i++) {
            t_bloque_memoria* actual = list_get(memoria->bloques_memoria, i);
            t_bloque_memoria* siguiente = list_get(memoria->bloques_memoria, i + 1);

            // Si hay dos huecos libres consecutivos... ¡FUSIÓN!
            if(actual->libre && siguiente->libre) {
                actual->tamanio += siguiente->tamanio;
                list_remove(memoria->bloques_memoria, i + 1);
                free(siguiente); // Limpiamos el nodo que sobra
                
                hubo_cambios = true;
                log_info(logger, "Consolidación: Nuevo hueco en Base %d, Tamaño %d", actual->base, actual->tamanio);
                break; // Rompemos el for y volvemos a evaluar el while
            }
        }
    }
}

void eliminar_segmento(uint32_t pid, uint32_t sid){
    t_proceso* proceso = buscar_proceso(pid);
    if (proceso == NULL)
        return;   

    char* key = string_itoa(sid);

    marcar_bloque_libre(pid, sid);
    
    // ¡LA LLAMAMOS ACÁ! Ni bien se marca libre, nos fijamos si se puede fusionar
    consolidar_huecos(); 
    
    dictionary_remove_and_destroy(proceso->contexto->tabla_segmentos, key, free);
    
    free(key);
}

t_segmento* buscar_segmento(uint32_t pid, uint32_t sid) {
    t_proceso* proceso = buscar_proceso(pid);

    if (proceso == NULL) {
        return NULL;
    }

    char* key = string_itoa(sid);
    t_segmento* segmento = dictionary_get(proceso->contexto->tabla_segmentos, key);
    free(key);

    return segmento;
}

// Si el segmento está en SWAP, lo trae a RAM antes de que alguien lo lea/escriba.
// Reusa la misma lógica de búsqueda de hueco + compactación que ya usás en
// des_suspender_proceso, pero acotada a UN solo segmento (no al proceso entero).
bool asegurar_segmento_en_ram(t_segmento* segmento, uint32_t pid) {
    if (!segmento->suspendido) {
        return true; // ya está en RAM, no hay nada que hacer
    }

    log_info(logger, "Segmento %d del PID %d está en SWAP. Restaurando antes de operar...",
             segmento->sid, pid);

    t_bloque_memoria* hueco_libre = buscar_hueco(segmento->tamanio);

    if (hueco_libre == NULL) {
        log_info(logger, "No hay hueco continuo para restaurar el segmento %d del PID %d. Solicitando compactación...",
                 segmento->sid, pid);

        op_code codigo = COMPACTACION;
        t_paquete* p_compactacion = crear_paquete(codigo);
        agregar_a_paquete(p_compactacion, &pid, sizeof(int));
        enviar_paquete(p_compactacion, memoria->fd_scheduler);
        eliminar_paquete(p_compactacion);

        compactar_memoria(); // pausa y hace el ida y vuelta con el Scheduler

        hueco_libre = buscar_hueco(segmento->tamanio);

        if (hueco_libre == NULL) {
            log_error(logger, "OOM: No se pudo restaurar el segmento %d del PID %d ni compactando.",
                      segmento->sid, pid);
            return false;
        }
    }

    segmento->base = hueco_libre->base;
    actualizar_bloques_memoria(segmento);
    restaurar_segmento_desde_swap(segmento);

    return true;
}

// Traduce una dirección lógica del proceso a una dirección física real de RAM.
// Hace lo mismo que la MMU de la CPU (mmu.c), pero corriendo del lado del
// Kernel Memory y justo antes de usar la dirección, contra la tabla de
// segmentos ACTUAL (post compactación / post desuspensión).
bool traducir_direccion_logica(uint32_t pid, uint32_t direccion_logica, uint32_t bytes_a_operar, uint32_t* direccion_fisica_resultado) {
    uint32_t tam_segmento = memoria_config->segment_max_size;
    uint32_t numero_segmento = direccion_logica / tam_segmento;
    uint32_t desplazamiento = direccion_logica % tam_segmento;

    t_segmento* segmento = buscar_segmento(pid, numero_segmento);

    if (segmento == NULL) {
        log_error(logger, "Segmentation Fault: PID %d no posee el segmento %d", pid, numero_segmento);
        return false;
    }

    if (desplazamiento + bytes_a_operar > segmento->tamanio) {
        log_error(logger, "Segmentation Fault: PID %d - desplazamiento %d + %d bytes excede el segmento %d (tamaño %d)",
                   pid, desplazamiento, bytes_a_operar, numero_segmento, segmento->tamanio);
        return false;
    }

    if (!asegurar_segmento_en_ram(segmento, pid)) {
        return false; // OOM real, no se pudo traer de SWAP
    }

    *direccion_fisica_resultado = segmento->base + desplazamiento;
    return true;
}