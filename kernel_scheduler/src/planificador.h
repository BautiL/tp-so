#ifndef PLANIFICADOR_H
#define PLANIFICADOR_H

#include <commons/log.h>
#include <semaphore.h>
#include "pcb.h"

extern int pid_counter;
extern t_list* procesos_creandose;
extern pthread_mutex_t mutex_procesos_creandose;

void inicializar_creacion_de_proceso(int pid, int prioridad, char* path);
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
//Planificador mediano plazo
void inicializarPlanificadorMedianoPlazo(void);
//Planificador corto plazo
void inicializarPlanificadorCortoPlazo(void);

//UTILS
t_list* obtener_lista_io(tipo_io tipo);
pthread_mutex_t* obtener_mutex_io(tipo_io tipo);
sem_t* obtener_sem_io(tipo_io tipo);
void manejar_bsod();

#endif