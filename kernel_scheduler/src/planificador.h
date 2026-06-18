#ifndef PLANIFICADOR_H
#define PLANIFICADOR_H

#include <commons/log.h>
#include "pcb.h"

typedef enum {
	FIFO = 1,
	RR = 2,
	MULTINIVEL = 3
} t_algoritmo_planificacion;

t_pcb* crear_pcb(int pid, int prioridad);
// proceso inicial
void crear_proceso_inicial(char* path);

// util
void enviar_proceso_a_cpu(int cpu_socket, t_pcb* pcb);

void finalizar_proceso(int pid);
void liberar_cpu(int socket_cpu);

//Gestion blockeados 
void inicializarGestionDeBlockeadosPorIO(void);
//Planificador largo plazo
void inicializarPlanificadorLargoPlazo(void);
//Planificador corto plazo
void inicializarPlanificadorCortoPlazo(void);

//UTILS
t_list* obtener_lista_io(tipo_io tipo);
pthread_mutex_t* obtener_mutex_io(tipo_io tipo);
sem_t* obtener_sem_io(tipo_io tipo);


#endif