#ifndef PLANIFICADOR_H
#define PLANIFICADOR_H

#include "pcb.h"
#include <semaphore.h>

extern int pid_counter;
extern pthread_mutex_t mutex_pid_counter;
extern t_list* procesos_creandose;
extern pthread_mutex_t mutex_procesos_creandose;

extern bool desuspension_en_curso;
extern pthread_mutex_t mutex_desuspension;
extern int pid_en_desuspension;

void inicializar_creacion_de_proceso(int pid, int prioridad, char* path);
t_pcb* crear_pcb(int pid, int prioridad);
void crear_proceso_inicial(char* path);

void manejar_bsod();

//Planificador largo plazo
void inicializarPlanificadorLargoPlazo(void);
//Planificador mediano plazo
void inicializarPlanificadorMedianoPlazo(void);
//Planificador corto plazo
void inicializarPlanificadorCortoPlazo(void);

void finalizar_proceso(int pid);
void intentar_desuspender();

#endif