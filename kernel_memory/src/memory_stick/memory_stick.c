#include <utils/utils.h>
#include <commons/string.h>
#include "memory_stick.h"
#include "../estructuras/estructuras.h"
#include "../logger/logger.h"
#include "signal.h"

void recibir_tamanio(int socket_memory_stick){
    t_buffer* buffer = recibir_buffer(socket_memory_stick);

    int tamanio;
    extraer_de_buffer(buffer, &tamanio, sizeof(int));
    char* ip_ms = extraer_string_de_buffer(buffer);
    char* puerto_ms = extraer_string_de_buffer(buffer);
    eliminar_buffer(buffer);

    log_info(logger, "## Memory Stick de %d bytes conectada", tamanio);

    pthread_mutex_lock(&mutex_procesos_memoria);

    t_info_stick* memory_stick = malloc(sizeof(t_info_stick));
    memory_stick->socket_fd = socket_memory_stick;
    memory_stick->base = memoria->tamanio_total;
    memory_stick->limite = memoria->tamanio_total + tamanio;
    memory_stick->tamanio = tamanio;
    memory_stick->ip = ip_ms;
    memory_stick->puerto = puerto_ms;

    //fusiono con el ultimo bloque si hay
    t_bloque_memoria* ultimo_bloque = list_get(memoria->bloques_memoria, list_size(memoria->bloques_memoria) - 1);

    bool libre = ultimo_bloque->libre;

    if(!libre) {
        t_bloque_memoria *nuevo_bloque = malloc(sizeof(t_bloque_memoria));
        nuevo_bloque->base = memoria->tamanio_total;
        nuevo_bloque->tamanio = tamanio;
        nuevo_bloque->libre = true;
        nuevo_bloque->pid = -1;
        nuevo_bloque->sid = -1;
        list_add(memoria->bloques_memoria, nuevo_bloque);
    } else {
        ultimo_bloque->tamanio += tamanio;
    }

    list_add(memoria->memory_sticks, memory_stick);
    memoria->tamanio_total = memoria->tamanio_total + tamanio;

    int fd_sched = memoria->fd_scheduler;
    pthread_mutex_unlock(&mutex_procesos_memoria);
    op_code disponible = MEMORIA_DISPONIBLE;
    t_paquete* p = crear_paquete(disponible);
    enviar_paquete(p, fd_sched);
    eliminar_paquete(p);
}

void recibir_bytes_lectura(int socket_ms) {
    t_buffer* buffer = recibir_buffer(socket_ms);
    uint32_t pid = extraer_uint32_del_buffer(buffer);
    uint32_t cantidad = extraer_uint32_del_buffer(buffer);

    char* pid_str = string_itoa(pid);

    pthread_mutex_lock(&mutex_procesos_memoria);
    t_lectura_pendiente* lectura = dictionary_get(memoria->lecturas_pendientes, pid_str);
    pthread_mutex_unlock(&mutex_procesos_memoria);

    free(pid_str);

    if (lectura != NULL) {
    pthread_mutex_lock(&lectura->mutex);
        if (lectura->bytes_recibidos + cantidad <= lectura->bytes_totales) {
            extraer_de_buffer(buffer, (char*)lectura->buffer + lectura->bytes_recibidos, cantidad);
            lectura->bytes_recibidos += cantidad;
        } else {
            log_error(logger, "Overflow detectado en lectura pendiente del PID %d. Descartando fragmento.", pid);
        }
        pthread_mutex_unlock(&lectura->mutex);
        sem_post(&lectura->sem_fin);
    }

    eliminar_buffer(buffer);
}


t_info_stick* obtener_ms_por_direccion(int direccion_actual){
    for(int i = 0; i < list_size(memoria->memory_sticks); i++){
        t_info_stick* ms = list_get(memoria->memory_sticks, i);

        if(ms->base <= direccion_actual && ms->limite > direccion_actual){
            return ms;
        }
    }
    return NULL;
}

void* pedir_datos_a_memory_stick(uint32_t pid, int dir_fisica_inicial, uint32_t total_bytes) {
    void* datos_finales = malloc(total_bytes);
    uint32_t bytes_restantes = total_bytes;
    uint32_t dir_actual = dir_fisica_inicial;
    uint32_t bytes_ya_leidos = 0;

    while(bytes_restantes > 0) {
        // buscamos stick
        t_info_stick* ms = obtener_ms_por_direccion(dir_actual);
        if(ms == NULL) {
            log_error(logger, "Falla física al leer: La dirección %d no existe.", dir_actual);
            free(datos_finales);
            return NULL;
        }

        // calculamos cuánto podemos leer
        uint32_t offset_local = dir_actual - ms->base; 
        uint32_t espacio_libre_en_stick = ms->limite - dir_actual;
        
        uint32_t bytes_a_leer_ahora = (bytes_restantes < espacio_libre_en_stick) ? bytes_restantes : espacio_libre_en_stick;

        // preparamos el semáforo y la estructura
        t_lectura_pendiente* lectura = malloc(sizeof(t_lectura_pendiente));
        lectura->buffer = malloc(bytes_a_leer_ahora);
        lectura->pid = pid;
        lectura->bytes_totales = bytes_a_leer_ahora;
        lectura->bytes_recibidos = 0;
        pthread_mutex_init(&lectura->mutex, NULL);
        sem_init(&lectura->sem_fin, 0, 0);

        char* pid_str = string_itoa(pid);
        dictionary_put(memoria->lecturas_pendientes, pid_str, lectura);

        // armamos el paquete y lo mandamos
        t_paquete* paquete = crear_paquete(LECTURA_MEMORIA);
        agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
        agregar_a_paquete(paquete, &offset_local, sizeof(uint32_t)); // <-- Esto evita el SegFault en MS
        agregar_a_paquete(paquete, &bytes_a_leer_ahora, sizeof(uint32_t));
        enviar_paquete(paquete, ms->socket_fd);
        eliminar_paquete(paquete);

        // esperamos que conteste
        pthread_mutex_unlock(&mutex_procesos_memoria);
        sem_wait(&lectura->sem_fin);
        pthread_mutex_lock(&mutex_procesos_memoria);


        // pegamos este pedacito en el buffer gigante final
        memcpy((char*)datos_finales + bytes_ya_leidos, lectura->buffer, bytes_a_leer_ahora);

        dictionary_remove(memoria->lecturas_pendientes, pid_str);
        free(pid_str);
        free(lectura->buffer);
        pthread_mutex_destroy(&lectura->mutex);
        sem_destroy(&lectura->sem_fin);
        free(lectura);

        // avanzamos los punteros para la próxima vuelta del while
        bytes_restantes -= bytes_a_leer_ahora;
        dir_actual += bytes_a_leer_ahora;
        bytes_ya_leidos += bytes_a_leer_ahora;
    }
    log_info(logger, "## PID: %d - LECTURA - Dir. Física: %d - Tamaño: %d", pid, dir_fisica_inicial, total_bytes);
    return datos_finales;
}

void escribir_datos_en_memory_stick(int dir_fisica_inicial, void* datos_a_escribir, uint32_t total_bytes, int pid) {
    uint32_t bytes_restantes = total_bytes;
    uint32_t dir_actual = dir_fisica_inicial;
    uint32_t bytes_ya_enviados = 0;

    while (bytes_restantes > 0) {
        // buscamos stick
        t_info_stick* stick_actual = obtener_ms_por_direccion(dir_actual);
        if (stick_actual == NULL) {
            log_error(logger, "Falla física: La dirección %d no existe para escribir.", dir_actual);
            return;
        }

        // calculamos el offset
        uint32_t offset_local = dir_actual - stick_actual->base;
        uint32_t espacio_libre_en_stick = stick_actual->tamanio - offset_local;
        
        uint32_t bytes_a_enviar_ahora = (bytes_restantes < espacio_libre_en_stick) ? bytes_restantes : espacio_libre_en_stick;

        // fragmentamos
        void* fragmento_a_enviar = malloc(bytes_a_enviar_ahora);
        memcpy(fragmento_a_enviar, (char*)datos_a_escribir + bytes_ya_enviados, bytes_a_enviar_ahora);

        t_paquete* paquete = crear_paquete(ESCRITURA_MEMORIA);
        agregar_a_paquete(paquete, &offset_local, sizeof(uint32_t));
        agregar_a_paquete(paquete, &bytes_a_enviar_ahora, sizeof(uint32_t));
        agregar_a_paquete(paquete, fragmento_a_enviar, bytes_a_enviar_ahora);
        
        enviar_paquete(paquete, stick_actual->socket_fd);
        eliminar_paquete(paquete);
        free(fragmento_a_enviar);

        pthread_mutex_unlock(&mutex_procesos_memoria);
        sem_wait(&sem_escritura_ms);
        pthread_mutex_lock(&mutex_procesos_memoria);

        bytes_restantes -= bytes_a_enviar_ahora;
        dir_actual += bytes_a_enviar_ahora;
        bytes_ya_enviados += bytes_a_enviar_ahora;
    }
    log_info(logger, "## PID: %d - ESCRITURA - Dir. Física: %d - Tamaño: %d", pid, dir_fisica_inicial, total_bytes);
}

void atender_memory_stick(int socket_memory_stick){

        while (1) {

        op_code codigo;

        int bytes = recv(socket_memory_stick, &codigo, sizeof(op_code), MSG_WAITALL);

        if (bytes <= 0) {
            log_warning(logger, "Memory Stick desconectado.");
            close(socket_memory_stick);
            int respuesta = MEMORIA_CORRUPTA;
            pthread_mutex_lock(&mutex_procesos_memoria);
            send(memoria->fd_scheduler, &respuesta, sizeof(op_code), 0);
            pthread_mutex_unlock(&mutex_procesos_memoria);
            log_error(logger, "BSOD: APAGANDO SISTEMA");
            raise(SIGINT);
            return;
        }

        switch(codigo) {

            //falta que el stick lo envie
            //organizar opcode en el utils
            case TAMANIO_STICK:
                recibir_tamanio(socket_memory_stick);
                break;

            case LECTURA_OK:
                recibir_bytes_lectura(socket_memory_stick);
                break;

            case ESCRITURA_OK:
                sem_post(&sem_escritura_ms);
                break;

            default:
                log_warning(logger, "Opcode desconocido.");
                break;
        }
    }
}