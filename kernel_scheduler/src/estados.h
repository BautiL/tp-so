#ifndef ESTADOS_H
#define ESTADOS_H 

#include <utils/utils.h>
#include<stdio.h>
#include<stdlib.h>
#include <commons/collections/list.h>
#include "pcb.h"

typedef struct estado
{
    estado_proceso estado;
    t_list* procesos;
}t_estado;

extern t_estado *estado_new;
extern t_estado *estado_ready;
extern t_estado *estado_exec;
extern t_estado *estado_block;
extern t_estado *estado_exit;

void inicializar_Estados(void);

#endif