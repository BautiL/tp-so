#ifndef ESTADOS_H
#define ESTADOS_H 

#include <utils/utils.h>
#include<stdio.h>
#include<stdlib.h>
#include <commons/collections/list.h>

typedef enum{
    NEW,
    READY,
    EXEC,
    EXIT,
    BLOCK,
    SUSP_BLOCK,
    SUSP_READY
} t_nombre_estado;

typedef struct estado
{
    t_nombre_estado estado;
    t_list* procesos;
}t_estado;

typedef struct pcb
{
    uint32_t pid;        
    t_nombre_estado estadoActual;
}t_pcb;

extern t_estado *estado_new;
extern t_estado *estado_ready;
extern t_estado *estado_exec;
extern t_estado *estado_block;
extern t_estado *estado_exit;

void inicializar_Estados(void);

#endif


// Para manejar el estado bloqueado pienso lo siguiente, crear un nuevo hilo que haga lo sig 
//While estado_block -> procesos != vacio ,  busco una io vacia el la lista de ios y mando a ejecutar a la io;
//cuando io finalizo escucho en el hilo, y toco la lista de ios con un semaforo mutex para liberar la io.  
// ALGO ASI PODRIA SER EL FLUJO