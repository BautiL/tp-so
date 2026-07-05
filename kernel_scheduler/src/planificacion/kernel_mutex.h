#ifndef KERNEL_MUTEX_H
#define KERNEL_MUTEX_H

#include <stdbool.h>
#include <pthread.h>
#include <commons/collections/list.h>
#include "pcb.h"

typedef struct {
    char* nombre;
    bool tomado;
    t_pcb* owner;
    t_list* bloqueados;
    pthread_mutex_t mutexInterno;

} t_mutex_kernel;


//Lista global de mutex
extern t_list* lista_mutex_kernel;

//Mutex para proteger la lista global
extern pthread_mutex_t mutex_lista_mutex;

//Inicializacion
void inicializar_mutex_kernel(void);

//Creacion
t_mutex_kernel* crear_mutex_kernel(char* nombre);

//Busqueda
t_mutex_kernel* buscar_mutex_kernel(char* nombre);

//Lock y unlock
int mutex_lock_kernel(t_mutex_kernel* mutex,t_pcb* pcb);

void mutex_unlock_kernel(t_mutex_kernel* mutex,t_pcb* pcb);

//Liberacion
void destruir_mutex_kernel(t_mutex_kernel* mutex);

void liberar_mutexes_de_proceso(t_pcb* pcb);

#endif