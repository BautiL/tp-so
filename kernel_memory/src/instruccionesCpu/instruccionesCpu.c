#include <utils/utils.h>
#include <commons/log.h>
#include "instruccionesCpu.h"
#include "../logger/logger.h"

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

void atender_cpu(int socket_cpu) {

    while (1) {

        op_code codigo;

        int bytes = recv(socket_cpu, &codigo, sizeof(op_code), MSG_WAITALL);

        if (bytes <= 0) {
            log_warning(logger, "CPU desconectada.");
            close(socket_cpu);
            return;
        }

        switch(codigo) {

            case SOLICITUD_INSTRUCCION:
                manejar_pedido_instruccion(socket_cpu);
                break;

            default:
                log_warning(logger, "Opcode desconocido.");
                break;
        }
    }
}