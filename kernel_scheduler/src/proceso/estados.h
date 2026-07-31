#ifndef ESTADOS_H
#define ESTADOS_H 

#include <utils/utils.h>
#include<stdio.h>
#include<stdlib.h>
#include <commons/collections/list.h>
#include "pcb.h"
#include "globals.h"

typedef struct estado
{
    estado_proceso estado;
    //FIFO Y RR
    t_list* procesos;
    //CMN
    t_list* colas_prioridad;

}t_estado;

typedef struct {
    int prioridadDeLaCola;
    t_algoritmo_planificacion algoritmoDeLaCola;
    t_list* procesos;
}t_cola_prioridad;

extern t_estado *estado_new;
extern t_estado *estado_ready;
extern t_estado *estado_exec;
extern t_estado *estado_block;
extern t_estado *estado_exit;
extern t_estado* estado_suspend_ready;
extern t_estado* estado_suspend_block;

extern pthread_mutex_t mutex_new;
extern pthread_mutex_t mutex_ready;
extern pthread_mutex_t mutex_exec;
extern pthread_mutex_t mutex_block;
extern pthread_mutex_t mutex_exit;
extern pthread_mutex_t mutex_suspend_ready;
extern pthread_mutex_t mutex_suspend_block;

extern sem_t procesosBlockeadosPorIO_Sleep;
extern sem_t procesosBlockeadosPorIO_Stdin;
extern sem_t procesosBlockeadosPorIO_Stdout;
extern sem_t procesosBlockeadosPorMutex;
extern sem_t procesosEnSuspendReady;

extern sem_t procesosEnReady;
extern sem_t procesosEnNew;

void inicializar_Estados_y_Semaforos(void);

void agregar_a_new(t_pcb *proceso);

//NEW->READY
void mover_new_a_ready(t_pcb* proceso);

//READY->EXIT
void mover_ready_a_exit(t_pcb* proceso);

//READY->EXEC
void mover_ready_a_exec(t_pcb* proceso);

//EXEC->READY
void mover_exec_a_ready(t_pcb* proceso);

//EXEC-> PRINCIPIO DE READY
void mover_de_exec_al_principio_de_la_cola_ready(t_pcb* pcb);

//EXEC->BLOCK
void mover_exec_a_block(t_pcb* proceso);

//EXEC->EXIT
void mover_exec_a_exit(t_pcb* proceso);

//BLOCK->READY
void mover_block_a_ready(t_pcb* proceso);

//BLOCK->EXIT
void mover_block_a_exit(t_pcb* proceso);

//SUSPENDREADY-> READY
void mover_suspend_ready_a_ready(t_pcb* proceso);

//SUPEND_BLOCK -> SUSPEND_READY
void mover_suspend_block_a_suspend_ready(t_pcb* proceso);

void mover_a_exit_desde_estado(t_pcb* pcb, estado_proceso estado_origen);

void mover_todos_a_exit(t_estado* estado);

void mover_de_exec_al_principio_de_la_cola_ready(t_pcb* pcb);

t_pcb* buscar_pcb_por_pid(int pid, t_estado* estado);

t_pcb* buscar_pcb_block_por_pid(int pid);

t_pcb* buscar_pcb_exec_por_pid(int pid);

t_pcb* buscar_pcb_ready_por_pid(int pid);

void iniciar_timer_suspension(t_pcb* pcb, int ciclo);

#endif
