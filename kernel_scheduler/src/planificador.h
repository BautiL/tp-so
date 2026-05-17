#ifndef PLANIFICADOR_H
#define PLANIFICADOR_H

#include <commons/collections/list.h>
#include <commons/log.h>
#include "pcb.h"

// init
void inicializar_planificador(t_log* logger);

// proceso inicial
void crear_proceso_inicial(char* path);

// planificador
void iniciar_planificador();

// CPUs
void agregar_cpu(int socket);

// util
void enviar_proceso_a_cpu(int cpu_socket, t_pcb* pcb);

void finalizar_proceso(int pid);
void liberar_cpu(int socket_cpu);


#endif