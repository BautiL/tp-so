#include <utils/utils.h>
#include <commons/string.h>
#include "memory_stick.h"
#include "../estructuras/estructuras.h"
#include "../logger/logger.h"

void recibir_tamanio(int socket_memory_stick){
    t_buffer* buffer = recibir_buffer(socket_memory_stick);

    int tamanio;
    extraer_de_buffer(buffer, &tamanio, sizeof(int));
    char* ip_ms = extraer_string_de_buffer(buffer);
    char* puerto_ms = extraer_string_de_buffer(buffer);
    eliminar_buffer(buffer);

    t_info_stick* memory_stick = malloc(sizeof(t_info_stick));
    memory_stick->socket_fd = socket_memory_stick;
    memory_stick->base = memoria->tamanio_total;
    memory_stick->limite = memoria->tamanio_total + tamanio;
    memory_stick->tamanio = tamanio;
    memory_stick->ip = ip_ms;         // Guardamos la IP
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

}

void recibir_bytes_lectura(int socket_ms) {
    t_buffer* buffer = recibir_buffer(socket_ms);

    uint32_t pid = extraer_uint32_del_buffer(buffer);
    uint32_t desplazamiento_buffer = extraer_uint32_del_buffer(buffer);
    uint32_t cantidad = extraer_uint32_del_buffer(buffer);

    t_lectura_pendiente* lectura = dictionary_get(memoria->lecturas_pendientes, string_itoa(pid));

    pthread_mutex_lock(&lectura->mutex);

    memcpy((char*)lectura->buffer + desplazamiento_buffer, (char*)buffer->stream + buffer->offset, cantidad);

    lectura->bytes_recibidos += cantidad;

    if(lectura->bytes_recibidos == lectura->bytes_totales)
        sem_post(&lectura->sem_fin);

    pthread_mutex_unlock(&lectura->mutex);

    eliminar_buffer(buffer);
}

/*
int recibir_bytes_lectura(int socket_memory_stick){
    t_buffer* buffer = recibir_buffer(socket_memory_stick);

    uint32_t pid = extraer_uint32_del_buffer(buffer);
    uint32_t cantidad_bytes = extraer_uint32_del_buffer(buffer);
    uint32_t bytes_lectura = extraer_uint32_del_buffer(buffer);

    eliminar_buffer(buffer);

    return bytes_lectura;
};
*/

t_info_stick* obtener_ms_por_direccion(int direccion_actual){
    for(int i = 0; i < list_size(memoria->memory_sticks); i++){
        t_info_stick* ms = list_get(memoria->memory_sticks, i);

        if(ms->base <= direccion_actual && ms->limite > direccion_actual){
            return ms;
        }
    }
    return NULL;
}

void* pedir_datos_a_memory_stick(uint32_t pid, int direccion_fisica, uint32_t tamanio) {
    // 1. Buscamos a qué stick pedirle los datos
    t_info_stick* ms = obtener_ms_por_direccion(direccion_fisica);
    if(ms == NULL) {
        log_error(logger, "No hay Memory Stick que contenga la dirección física %d", direccion_fisica);
        return NULL;
    }

    // 2. Preparamos tu estructura de lectura asíncrona
    t_lectura_pendiente* lectura = malloc(sizeof(t_lectura_pendiente));
    lectura->buffer = malloc(tamanio);
    lectura->bytes_recibidos = 0;
    lectura->bytes_totales = tamanio;
    pthread_mutex_init(&lectura->mutex, NULL);
    sem_init(&lectura->sem_fin, 0, 0);

    // Registramos la lectura en tu diccionario global usando el PID
    dictionary_put(memoria->lecturas_pendientes, string_itoa(pid), lectura);

    // 3. Enviamos el pedido al Memory Stick
    t_paquete* paquete = crear_paquete(LECTURA_MEMORIA); // O el opcode que uses
    agregar_a_paquete(paquete, &direccion_fisica, sizeof(int));
    agregar_a_paquete(paquete, &tamanio, sizeof(uint32_t));
    enviar_paquete(paquete, ms->socket_fd); // Acá usamos el socket que encontramos
    eliminar_paquete(paquete);

    // 4. Frenamos ESTE hilo hasta que tu hilo atender_memory_stick haga el sem_post
    sem_wait(&lectura->sem_fin);

    // 5. Limpiamos y devolvemos los datos
    void* datos_finales = malloc(tamanio);
    memcpy(datos_finales, lectura->buffer, tamanio);
    
    // Acá liberás las estructuras temporales de la lectura...
    
    return datos_finales;
}

void escribir_datos_en_memory_stick(int direccion_fisica, void* datos, uint32_t tamanio) {
    t_info_stick* ms = obtener_ms_por_direccion(direccion_fisica);
    if(ms == NULL) {
        log_error(logger, "No hay Memory Stick que contenga la dirección física %d", direccion_fisica);
        return NULL;
    }

    t_paquete* paquete = crear_paquete(ESCRITURA_MEMORIA);
    agregar_a_paquete(paquete, &direccion_fisica, sizeof(int));
    agregar_a_paquete(paquete, &tamanio, sizeof(uint32_t));
    agregar_a_paquete(paquete, datos, tamanio);
    
    enviar_paquete(paquete, ms->socket_fd);
    eliminar_paquete(paquete);
}

void atender_memory_stick(int socket_memory_stick){

        while (1) {

        op_code codigo;

        int bytes = recv(socket_memory_stick, &codigo, sizeof(op_code), MSG_WAITALL);

        if (bytes <= 0) {
            log_warning(logger, "Memory Stick desconectado.");
            close(socket_memory_stick);
            int respuesta = MEMORIA_CORRUPTA;
            send(memoria->fd_scheduler, &respuesta, sizeof(op_code), 0);
            return;
        }

        switch(codigo) {

            //falta que el stick lo envie
            //organizar opcode en el utils
            case TAMANIO_STICK:
                recibir_tamanio(socket_memory_stick);
                int respuesta = MEMORIA_DISPONIBLE;
                send(memoria->fd_scheduler, &respuesta, sizeof(op_code), 0);
                break;

            case LECTURA_OK:
                recibir_bytes_lectura(socket_memory_stick);
                break;

            default:
                log_warning(logger, "Opcode desconocido.");
                break;
        }
    }
}