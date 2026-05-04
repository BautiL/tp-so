#include "estados.h"
t_estado *estado_new = NULL;
t_estado *estado_ready = NULL;
t_estado *estado_exec = NULL;
t_estado *estado_block = NULL;
t_estado *estado_exit = NULL;

static t_estado* crear_estado(t_nombre_estado nombre) {
    t_estado* estado = malloc(sizeof(t_estado));
    if (estado == NULL) {
        return NULL;
    }

    estado->estado = nombre;
    estado->procesos = list_create();

    if (estado->procesos == NULL) {
        free(estado);
        return NULL;
    }
    return estado;
}

void destruir_estado(t_estado *estado) {
    if (estado == NULL) {
        return;
    }

    if (estado->procesos != NULL) {
        list_destroy(estado->procesos);
    }

    free(estado);
}

static void mover_proceso(t_pcb* proceso, t_estado* cola_origen, t_estado* cola_destino, t_nombre_estado nuevo_estado) {
    if (proceso == NULL || cola_origen == NULL || cola_destino == NULL) {
        return;
    }

    if (cola_origen->procesos != NULL) {
        list_remove_element(cola_origen->procesos, proceso);
    }

    proceso->estadoActual = nuevo_estado;

    if (cola_destino->procesos != NULL) {
        list_add(cola_destino->procesos, proceso);
    }
}

void inicializar_Estados(void) {
    estado_new = crear_estado(NEW);
    estado_ready = crear_estado(READY);
    estado_exec = crear_estado(EXEC);
    estado_block = crear_estado(BLOCK);
    estado_exit = crear_estado(EXIT);
}

