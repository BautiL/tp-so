#include "kernel_mutex.h"
#include "proceso/estados.h"
#include "conexion/conexion.h"

t_list* lista_mutex_kernel = NULL;
pthread_mutex_t mutex_lista_mutex = PTHREAD_MUTEX_INITIALIZER;

static void cambiar_prioridad(t_pcb* pcb, int nueva_prioridad)
{
    if (pcb == NULL)
    {
        return;
    }

    if (pcb->prioridad == nueva_prioridad)
    {
        return;
    }

    log_info(logger,"## (%d) Cambio de prioridad: %d - %d",pcb->pid,pcb->prioridad,nueva_prioridad);

    pcb->prioridad = nueva_prioridad;
}

//==============================================================
// INIT
//==============================================================

void inicializar_mutex_kernel(void) {
    lista_mutex_kernel = list_create();
}

//==============================================================
// HELPERS
//==============================================================

static int prioridad_minima_bloqueados(t_list* bloqueados) {
    int min = 9999;
    for (int i = 0; i < list_size(bloqueados); i++) {
        t_pcb* p = list_get(bloqueados, i);
        if (p->prioridad_original < min) {
            min = p->prioridad_original;
        }
    }
    return min;
}

//==============================================================
// CREAR
//==============================================================

t_mutex_kernel* crear_mutex_kernel(char* nombre) {

    t_mutex_kernel* nuevo = malloc(sizeof(t_mutex_kernel));

    nuevo->nombre = strdup(nombre);
    nuevo->tomado = false;
    nuevo->owner = NULL;
    nuevo->bloqueados = list_create();
    pthread_mutex_init(&nuevo->mutexInterno, NULL);

    pthread_mutex_lock(&mutex_lista_mutex);
    list_add(lista_mutex_kernel, nuevo);
    pthread_mutex_unlock(&mutex_lista_mutex);

    return nuevo;
}

//==============================================================
// BUSCAR
//==============================================================

t_mutex_kernel* buscar_mutex_kernel(char* nombre) {

    pthread_mutex_lock(&mutex_lista_mutex);

    for (int i = 0; i < list_size(lista_mutex_kernel); i++) {

        t_mutex_kernel* mutex = list_get(lista_mutex_kernel, i);

        if (strcmp(mutex->nombre, nombre) == 0) {

            pthread_mutex_unlock(&mutex_lista_mutex);
            return mutex;
        }
    }

    pthread_mutex_unlock(&mutex_lista_mutex);
    return NULL;
}

//==============================================================
// LOCK
//==============================================================

int mutex_lock_kernel(t_mutex_kernel* mutex, t_pcb* pcb) {

    pthread_mutex_lock(&mutex->mutexInterno);

    //==========================================================
    // SI ESTA LIBRE
    //==========================================================

    if (!mutex->tomado) {

        mutex->tomado = true;
        mutex->owner = pcb;
        log_info(logger,"## (%d) Toma el Mutex %s",pcb->pid,mutex->nombre);
        pthread_mutex_unlock(&mutex->mutexInterno);
        return 1;
    }

    //==========================================================
    // SI ESTA TOMADO → cola FIFO
    //==========================================================

    list_add(mutex->bloqueados, pcb);

    //==========================================================
    // HERENCIA DE PRIORIDAD
    // recalcular el minimo de toda la lista de bloqueados
    // y asignarselo al owner si corresponde
    //==========================================================

    int min_prio = prioridad_minima_bloqueados(mutex->bloqueados);

    if (min_prio < mutex->owner->prioridad_original) {
        cambiar_prioridad(mutex->owner, min_prio);
    } else {
        cambiar_prioridad(mutex->owner, mutex->owner->prioridad_original);
    }

    pthread_mutex_unlock(&mutex->mutexInterno);
    
    pcb->estado_de_bloqueo= BLOCK_ESPERANDO_MUTEX;
    mover_exec_a_block(pcb);
    
    return 0;
}

//==============================================================
// UNLOCK
//==============================================================

void mutex_unlock_kernel(t_mutex_kernel* mutex, t_pcb* pcb) {

    pthread_mutex_lock(&mutex->mutexInterno);

    //==========================================================
    // VALIDACION OWNER
    //==========================================================

    if (mutex->owner != pcb) {
        pthread_mutex_unlock(&mutex->mutexInterno);
        return;
    }

    log_info(logger,"## (%d) Libera el Mutex %s",pcb->pid,mutex->nombre);
    //==========================================================
    // RESTAURAR PRIORIDAD ORIGINAL DEL OWNER
    //==========================================================

    cambiar_prioridad(pcb, pcb->prioridad_original);

    //==========================================================
    // NO HAY BLOQUEADOS
    //==========================================================

    if (list_is_empty(mutex->bloqueados)) {

        mutex->tomado = false;
        mutex->owner = NULL;

        pthread_mutex_unlock(&mutex->mutexInterno);
        return;
    }

    //==========================================================
    // HAY BLOQUEADOS → FIFO: sacar el primero (indice 0)
    //==========================================================

    t_pcb* siguiente = list_remove(mutex->bloqueados, 0);
    mutex->owner = siguiente;
    log_info(logger,"## (%d) Toma el Mutex %s",siguiente->pid,mutex->nombre);
    //==========================================================
    // el nuevo owner hereda prioridad si quedan bloqueados
    //==========================================================

    if (!list_is_empty(mutex->bloqueados)) {
        int min_prio = prioridad_minima_bloqueados(mutex->bloqueados);
        if (min_prio < siguiente->prioridad_original) {
            cambiar_prioridad(siguiente,min_prio);
        }
    }

    pthread_mutex_unlock(&mutex->mutexInterno);

    pthread_mutex_lock(&mutex_block);

    estado_proceso estado_actual = siguiente->estado;

     if (estado_actual == BLOCK)
    {
        siguiente->suspension_cancelada = true;
    }

    pthread_mutex_unlock(&mutex_block);

    if (estado_actual == BLOCK)
    {
        mover_block_a_ready(siguiente);
        siguiente->estado_de_bloqueo = NO_BLOCK;
    }
    else if (estado_actual == SUSP_BLOCK)
    {
        mover_suspend_block_a_suspend_ready(siguiente);
        siguiente->estado_de_bloqueo = NO_BLOCK;
    }
}

//==============================================================
// DESTRUIR
//==============================================================

void destruir_mutex_kernel(t_mutex_kernel* mutex) {

    if (mutex == NULL) {
        return;
    }

    free(mutex->nombre);
    list_destroy(mutex->bloqueados);
    pthread_mutex_destroy(&mutex->mutexInterno);
    free(mutex);
}


void liberar_mutexes_de_proceso(t_pcb* pcb)
{
    pthread_mutex_lock(&mutex_lista_mutex);

    for (int i = 0; i < list_size(lista_mutex_kernel); i++)
    {
        t_mutex_kernel* mutex = list_get(lista_mutex_kernel, i);

        pthread_mutex_lock(&mutex->mutexInterno);

        //==================================================
        // SI ES OWNER DEL MUTEX
        //==================================================

        if (mutex->owner == pcb)
        {
            log_info(logger,"## (%d) Libera el Mutex %s",pcb->pid,mutex->nombre);

            cambiar_prioridad(pcb, pcb->prioridad_original);

            if (list_is_empty(mutex->bloqueados))
            {
                mutex->owner = NULL;
                mutex->tomado = false;
            }
            else
            {
                t_pcb* siguiente = list_remove(mutex->bloqueados, 0);

                mutex->owner = siguiente;
                mutex->tomado = true;

                log_info(logger,"## (%d) Toma el Mutex %s",siguiente->pid,mutex->nombre);

                if (!list_is_empty(mutex->bloqueados))
                {
                    int min_prio =prioridad_minima_bloqueados(mutex->bloqueados);
                    
                    if (min_prio < siguiente->prioridad_original)
                    {
                        cambiar_prioridad(siguiente, min_prio);
                    }
                }

                pthread_mutex_unlock(&mutex->mutexInterno);

                pthread_mutex_lock(&mutex_block);

                estado_proceso estado_actual =siguiente->estado;

                if (estado_actual == BLOCK)
                {
                    siguiente->suspension_cancelada = true;
                }

                pthread_mutex_unlock(&mutex_block);

                if (estado_actual == BLOCK)
                {
                    mover_block_a_ready(siguiente);
                    siguiente->estado_de_bloqueo = NO_BLOCK;
                }
                else if (estado_actual == SUSP_BLOCK)
                {
                    mover_suspend_block_a_suspend_ready(siguiente);

                    siguiente->estado_de_bloqueo = NO_BLOCK;
                }
                continue;
            }
        }
        //==================================================
        // SI ESTABA ESPERANDO ESTE MUTEX
        //==================================================
        if (list_remove_element(mutex->bloqueados,pcb))
        {
            if (mutex->owner != NULL)
            {
                int min_prio = prioridad_minima_bloqueados(mutex->bloqueados);

                if (list_is_empty(mutex->bloqueados))
                {
                    cambiar_prioridad(mutex->owner, mutex->owner->prioridad_original);
                }
                else if (min_prio <mutex->owner->prioridad_original)
                {
                    cambiar_prioridad(mutex->owner, min_prio);
                }
                else
                {
                    cambiar_prioridad(mutex->owner, mutex->owner->prioridad_original);
                }
            }
        }
        pthread_mutex_unlock(&mutex->mutexInterno);
    }
    pthread_mutex_unlock(&mutex_lista_mutex);
}