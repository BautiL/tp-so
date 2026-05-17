#ifndef PCB_H
#define PCB_H

#include <stdint.h>

typedef enum {
    NEW,
    READY,
    EXEC,
    BLOCK,
    SUSP_BLOCK,
    SUSP_READY,
    EXIT
} estado_proceso;

typedef struct {
    int pid;
    int prioridad;
    int prioridad_original;

    estado_proceso estado;

} t_pcb;

#endif