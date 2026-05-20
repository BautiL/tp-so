#ifndef PLANIFICADOR_H
#define PLANIFICADOR_H

#include <commons/log.h>
#include "pcb.h"

t_pcb* crear_pcb(int pid, int prioridad);

// init
void inicializar_planificador(void);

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

//Gestion blockeados 
void inicializarGestionDeBlockeadosPorIO(void);

#endif