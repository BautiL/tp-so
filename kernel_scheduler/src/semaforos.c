#include "semaforos.h"

t_list* lista_mutex_kernel = NULL;
pthread_mutex_t mutex_lista_mutex = PTHREAD_MUTEX_INITIALIZER;

//==============================================================
// INIT
//==============================================================

void inicializar_mutex_kernel(void) {
    lista_mutex_kernel = list_create();
}

//==============================================================
// HELPERS
//==============================================================

static bool tiene_mayor_prioridad(void* a,void* b) {

    t_pcb* pcbA = (t_pcb*) a;
    t_pcb* pcbB = (t_pcb*) b;
    // PRIORIDAD MAS CHICA = MAS PRIORIDAD
    return pcbA->prioridad < pcbB->prioridad;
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
    pthread_mutex_init(&nuevo->mutexInterno,NULL);
    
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

    for(int i = 0;
        i < list_size(lista_mutex_kernel);
        i++) {

        t_mutex_kernel* mutex =
            list_get(lista_mutex_kernel, i);

        if(strcmp(mutex->nombre,
                  nombre) == 0) {

            pthread_mutex_unlock(
                &mutex_lista_mutex
            );

            return mutex;
        }
    }

    pthread_mutex_unlock(&mutex_lista_mutex);

    return NULL;
}


//==============================================================
// LOCK
//==============================================================

void mutex_lock_kernel(t_mutex_kernel* mutex,t_pcb* pcb) {

    pthread_mutex_lock(&mutex->mutexInterno);

    //==========================================================
    // SI ESTA LIBRE
    //==========================================================

    if(!mutex->tomado) {

        mutex->tomado = true;

        mutex->owner = pcb;

        pthread_mutex_unlock(
            &mutex->mutexInterno
        );

        return;
    }

    //==========================================================
    // SI ESTA TOMADO
    //==========================================================

    list_add_sorted(mutex->bloqueados,
                    pcb,
                    tiene_mayor_prioridad);

    pthread_mutex_unlock(
        &mutex->mutexInterno
    );

    mover_exec_a_block(pcb);
}

//==============================================================
// UNLOCK
//==============================================================

void mutex_unlock_kernel(t_mutex_kernel* mutex,
                         t_pcb* pcb) {

    pthread_mutex_lock(&mutex->mutexInterno);

    //==========================================================
    // VALIDACION OWNER
    //==========================================================

    if(mutex->owner != pcb) {

        pthread_mutex_unlock(
            &mutex->mutexInterno
        );

        return;
    }

    //==========================================================
    // NO HAY BLOQUEADOS
    //==========================================================

    if(list_is_empty(mutex->bloqueados)) {

        mutex->tomado = false;

        mutex->owner = NULL;

        pthread_mutex_unlock(
            &mutex->mutexInterno
        );

        return;
    }

    //==========================================================
    // HAY BLOQUEADOS
    //==========================================================

    t_pcb* siguiente =
        list_remove(mutex->bloqueados, 0);

    mutex->owner = siguiente;

    pthread_mutex_unlock(
        &mutex->mutexInterno
    );

    mover_block_a_ready(siguiente);
}

//==============================================================
// DESTRUIR
//==============================================================

void destruir_mutex_kernel(t_mutex_kernel* mutex) {

    if(mutex == NULL) {
        return;
    }

    free(mutex->nombre);

    list_destroy(mutex->bloqueados);

    pthread_mutex_destroy(
        &mutex->mutexInterno
    );

    free(mutex);
}

/*

REVISAR EL TEMA MUTEX, POR AHORA ES UN ESQUEMA BASICO.
No se como ni donde se usan exactamente para saber como 
funciona, por ende por ahora se inicializa con un nombre,
en un futuro puede ser un enum que represente un recurso.

La lista de bloqueados de cada semaforos ya esta ordenada 
por prioridad por ende se puede usar tranquilamente sacando 
el primer elemento de la lista.

la lista de mutex general, guarda todos los mutex que hay 
en el sistema.

*/