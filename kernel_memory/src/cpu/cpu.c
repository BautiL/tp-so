#include <utils/utils.h>
#include <commons/log.h>
#include "../logger/logger.h"
#include "../estructuras/estructuras.h"
#include "../procesos/procesos.h"
#include "../memory_stick/memory_stick.h"
#include "cpu.h"

void enviar_instruccion(int socket, char* instruccion) {

    op_code codigo = SOLICITUD_INSTRUCCION;

    // Solo la cantidad real de caracteres (sin el + 1)
    int size = strlen(instruccion); 
 
    send(socket, &codigo, sizeof(op_code), 0);
    send(socket, &size, sizeof(int), 0);
    send(socket, instruccion, size, 0);
    
}

char* obtener_instruccion(uint32_t pid, uint32_t pc) {
    // 1. Buscamos la estructura administrativa del proceso en memoria
    t_proceso* proceso = buscar_proceso(pid);

    if (proceso == NULL) {
        log_error(logger, "Error: No se encontro el PID %u en memoria", pid);
        return NULL;
    }

    // 2. Buscamos la instrucción específica usando el Program Counter como índice
    // (Asegurate de que el campo se llame 'instrucciones' o cambialo al nombre real de tu lista en t_proceso)
    char* instruccion_real = list_get(proceso->instrucciones, pc);

    if (instruccion_real == NULL) {
        log_error(logger, "Error: El PC %u esta fuera de los limites para el PID %u", pc, pid);
        return NULL;
    }

    // 3. Devolvemos una COPIA de la instrucción (Clonamos el string)
    // Esto salva a la instrucción original en la lista, permitiendo que 
    // manejar_pedido_instruccion le haga un free() tranquilo al paquete enviado.
    return instruccion_real;
}

void manejar_pedido_instruccion(int socket_cpu) {
    // 1. Consumimos todo el buffer de la red (esto saca el "8" del medio)
    t_buffer* buffer = recibir_buffer(socket_cpu);

    // 2. Extraemos los valores reales
    uint32_t pid;
    uint32_t pc;
    extraer_de_buffer(buffer, &pid, sizeof(uint32_t));
    extraer_de_buffer(buffer, &pc, sizeof(uint32_t));

    // Ahora sí va a decir PID=0 PC=0, PID=0 PC=1, etc.
    log_info(logger, "Pedido instruccion PID=%u PC=%u", pid, pc);

    char* instruccion = obtener_instruccion(pid, pc);

    enviar_instruccion(socket_cpu, instruccion);

    eliminar_buffer(buffer);
}

//ARREGLAR
//yo mando un diccionario y cpu recibe una lista
void enviar_contexto(int socket_cpu, int pid){

    t_proceso* proceso = buscar_proceso(pid);

    t_paquete* paquete = crear_paquete(CONTEXTO_EJECUCION);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    agregar_a_paquete(paquete, &proceso->contexto->pc, sizeof(int32_t));
    agregar_a_paquete(paquete, &proceso->contexto->ax, sizeof(int32_t));
    agregar_a_paquete(paquete, &proceso->contexto->bx, sizeof(int32_t));
    agregar_a_paquete(paquete, &proceso->contexto->cx, sizeof(int32_t));
    agregar_a_paquete(paquete, &proceso->contexto->dx, sizeof(int32_t));
    agregar_a_paquete(paquete, &proceso->contexto->eax, sizeof(int32_t));
    agregar_a_paquete(paquete, &proceso->contexto->ebx, sizeof(int32_t));
    agregar_a_paquete(paquete, &proceso->contexto->ecx, sizeof(int32_t));
    agregar_a_paquete(paquete, &proceso->contexto->edx, sizeof(int32_t));
    agregar_a_paquete(paquete, &proceso->contexto->si, sizeof(int32_t));
    agregar_a_paquete(paquete, &proceso->contexto->di, sizeof(int32_t));
    
    // =================================================================
    // ENVIAR LOS SEGMENTOS LINEALMENTE
    // =================================================================
    
    // 1. Creamos la lista temporal
    t_list* lista_temporal = list_create();

    // 2. Declaramos la función auxiliar ACÁ ADENTRO (Nested Function de GCC)
    // El iterador del diccionario le va a pasar cada clave y cada segmento a esta función
    void extraer_segmento(char* key, void* value) {
        // Al estar anidada, puede ver y modificar la 'lista_temporal' de afuera
        list_add(lista_temporal, value);
    }

    // 3. Ejecutamos el iterador de las commons
    dictionary_iterator(proceso->contexto->tabla_segmentos, extraer_segmento);
    
    // 4. Ahora sí, empaquetamos
    int cantidad = list_size(lista_temporal);
    agregar_a_paquete(paquete, &cantidad, sizeof(int));

    // Iteramos de forma secuencial metiendo cada campo al paquete
    for (int i = 0; i < cantidad; i++) {
        t_segmento* seg = list_get(lista_temporal, i); 
        
        agregar_a_paquete(paquete, &(seg->sid), sizeof(uint32_t));
        agregar_a_paquete(paquete, &(seg->base), sizeof(uint32_t));
        agregar_a_paquete(paquete, &(seg->tamanio), sizeof(uint32_t));
    }

    // 5. Destruimos el "transporte" sin matar a los segmentos reales
    list_destroy(lista_temporal);

    // =================================================================

    enviar_paquete(paquete, socket_cpu);
    eliminar_paquete(paquete);
}

void actualizar_contexto(int socket_cpu, t_buffer* buffer){
    uint32_t pid = extraer_uint32_del_buffer(buffer);
    t_proceso* proceso = buscar_proceso(pid);

    proceso->contexto->pc = extraer_uint32_del_buffer(buffer);
    proceso->contexto->ax = extraer_uint32_del_buffer(buffer);
    proceso->contexto->bx = extraer_uint32_del_buffer(buffer);
    proceso->contexto->cx = extraer_uint32_del_buffer(buffer);
    proceso->contexto->dx = extraer_uint32_del_buffer(buffer);
    proceso->contexto->eax = extraer_uint32_del_buffer(buffer);
    proceso->contexto->ebx = extraer_uint32_del_buffer(buffer);
    proceso->contexto->ecx = extraer_uint32_del_buffer(buffer);
    proceso->contexto->edx = extraer_uint32_del_buffer(buffer);
    proceso->contexto->si = extraer_uint32_del_buffer(buffer);
    proceso->contexto->di = extraer_uint32_del_buffer(buffer);

    int respuesta = CONTEXTO_ACTUALIZADO_OK;
    send(socket_cpu, &respuesta, sizeof(op_code), 0);
}

void enviar_info_ms(int socket_cpu, uint32_t direccion_fisica) {
    t_info_stick* ms = obtener_ms_por_direccion(direccion_fisica);
    
    if(ms != NULL) {
        t_paquete* paquete = crear_paquete(RESPUESTA_STICK_INFO);
        
        // 1. IP
        int len_ip = strlen(ms->ip) + 1;
        agregar_a_paquete(paquete, &len_ip, sizeof(int));
        agregar_a_paquete(paquete, ms->ip, len_ip);

        // 2. Puerto
        int len_puerto = strlen(ms->puerto) + 1;
        agregar_a_paquete(paquete, &len_puerto, sizeof(int));
        agregar_a_paquete(paquete, ms->puerto, len_puerto);

        // 3. El resto de las variables matemáticas
        agregar_a_paquete(paquete, &ms->base, sizeof(uint32_t));
        agregar_a_paquete(paquete, &ms->limite, sizeof(uint32_t));
        agregar_a_paquete(paquete, &ms->tamanio, sizeof(uint32_t));
        
        enviar_paquete(paquete, socket_cpu);
        eliminar_paquete(paquete);
    } 
    else {
        // Descomentá esta protección vital para que la CPU no se cuelgue si falla
        int respuesta = ERROR_DIRECCION_INVALIDA; // Asegurate de que esté en tu enum
        send(socket_cpu, &respuesta, sizeof(op_code), 0);
    }
}

void atender_cpu(int socket_cpu){

    while (1) {
        log_info(logger, "Solicitud recibida de CPU (FD: %d)", socket_cpu);

        op_code codigo;

        int bytes = recv(socket_cpu, &codigo, sizeof(op_code), MSG_WAITALL);

        if (bytes <= 0) {
            log_warning(logger, "CPU desconectada.");
            close(socket_cpu);
            return;
        }
        log_info(logger, "antes del switch codigo: %d", codigo);
        switch(codigo) {

            case SOLICITUD_CONTEXTO: {
                t_buffer* buffer = recibir_buffer(socket_cpu);
                int pid;
                extraer_de_buffer(buffer, &pid, sizeof(int));
                enviar_contexto(socket_cpu, pid);
                eliminar_buffer(buffer);
                break;
            }

            case ACTUALIZAR_CONTEXTO: {
                t_buffer* buffer = recibir_buffer(socket_cpu);
                actualizar_contexto(socket_cpu, buffer);
                eliminar_buffer(buffer);
                break;
            }

            case CONSULTA_STICK_POR_DIRECCION: {
                t_buffer* buffer = recibir_buffer(socket_cpu);
                int direccion_fisica;
                extraer_de_buffer(buffer, &direccion_fisica, sizeof(uint32_t));
                enviar_info_ms(socket_cpu, direccion_fisica);
                eliminar_buffer(buffer);
                break;
            }

            case SOLICITUD_INSTRUCCION:{
                log_info(logger, "Solicitud de instruccion recibida de CPU (FD: %d)", socket_cpu);
                manejar_pedido_instruccion(socket_cpu);
                break;
            }
            default: {
                log_warning(logger, "Opcode desconocido.");
                break;
            }
        }
    }
}