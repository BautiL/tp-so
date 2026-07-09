#include <utils/utils.h>
#include <commons/log.h>
#include "../logger/logger.h"
#include "../estructuras/estructuras.h"
#include "../procesos/procesos.h"
#include "../memory_stick/memory_stick.h"
#include "cpu.h"

void enviar_instruccion(int socket, char* instruccion) {

    op_code codigo = SOLICITUD_INSTRUCCION;

    int size = strlen(instruccion) + 1;
 
    send(socket, &codigo, sizeof(op_code), 0);
    //printf("%d\n", codigo);

    send(socket, &size, sizeof(int), 0);
    //printf("%d\n", size);

    send(socket, instruccion, size, 0);
    //printf("%s\n", instruccion);
    
}

char* obtener_instruccion(int pid, int pc) {
    //TODO
    //buscar y leer archivo de instrucciones
    //por ahora devuelvo una instruccion
/*
    char path[100];
    sprintf(path, "instruccion%d.txt", pid);

    FILE* archivo = fopen(path, "r");

    if (archivo == NULL)
        return strdup("ERROR");

    char linea[256];
    int linea_actual = 0;

    while (fgets(linea, sizeof(linea), archivo)) {

        if (linea_actual == pc) {

            fclose(archivo);

            linea[strcspn(linea, "\n")] = '\0';

            return strdup(linea);
        }

        linea_actual++;
    }

    fclose(archivo);

    return strdup("FIN");
    */
    return strdup("SET AX 5");
}

void manejar_pedido_instruccion(int socket_cpu) {

    int pid;
    int pc;

    recv(socket_cpu, &pid, sizeof(int), MSG_WAITALL);
    recv(socket_cpu, &pc, sizeof(int), MSG_WAITALL);

    log_info(logger, "Pedido instruccion PID=%d PC=%d", pid, pc);

    char* instruccion = obtener_instruccion(pid, pc);

    enviar_instruccion(socket_cpu, instruccion);

    free(instruccion);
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
    int cantidad = dictionary_size(proceso->contexto->tabla_segmentos);
    agregar_a_paquete(paquete, &cantidad, sizeof(int));
    //falta enviar los segmentos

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

void enviar_info_ms(int socket_cpu, uint32_t direccion_fisica){
    t_info_stick* ms = obtener_ms_por_direccion(direccion_fisica);
    
    if(ms != NULL){
        t_paquete* paquete = crear_paquete(RESPUESTA_STICK_INFO);
        //falta el ip y el puerto. lo tengo que guardar cuando se conecta un ms nuevo
        agregar_a_paquete(paquete, &ms->base ,sizeof(uint32_t));
        agregar_a_paquete(paquete, &ms->limite ,sizeof(uint32_t));
        agregar_a_paquete(paquete, &ms->tamanio ,sizeof(uint32_t));
        
        enviar_paquete(paquete, socket_cpu);
        eliminar_paquete(paquete);
    } 
    //este opcode no existe pero vi un comentario en cpu que tenia que devolver esto
    /*
    else {
        int respuesta = ERROR_DIRECCION_INVALIDA;
        send(socket_cpu, &respuesta, sizeof(op_code));
    }
    */
}

void atender_cpu(int socket_cpu){

    while (1) {

        op_code codigo;

        int bytes = recv(socket_cpu, &codigo, sizeof(op_code), MSG_WAITALL);

        if (bytes <= 0) {
            log_warning(logger, "CPU desconectada.");
            close(socket_cpu);
            return;
        }

        switch(codigo) {

            case SOLICITUD_CONTEXTO: {
                t_buffer* buffer = recibir_buffer(socket_cpu);
                int pid;
                extraer_de_buffer(buffer, &pid, sizeof(int));
                enviar_contexto(socket_cpu, pid);
            }

            case ACTUALIZAR_CONTEXTO: {
                t_buffer* buffer = recibir_buffer(socket_cpu);
                actualizar_contexto(socket_cpu, buffer);
            }

            case CONSULTA_STICK_POR_DIRECCION: {
                t_buffer* buffer = recibir_buffer(socket_cpu);
                int direccion_fisica;
                extraer_de_buffer(buffer, &direccion_fisica, sizeof(uint32_t));
                enviar_info_ms(socket_cpu, direccion_fisica);
            }

            case SOLICITUD_INSTRUCCION:{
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