#ifndef CHECK_INTERRUPT_H_
#define CHECK_INTERRUPT_H_

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    INT_QUANTUM,
    INT_DESALOJO_POR_PRIORIDAD,
    INT_DESALOJO_POR_COMPACTACION,
    INT_DESALOJO_USUARIO,
    SIN_INTERRUPCION
} t_motivo_interrupcion;

void* manejar_interrupt(void* arg);
bool check_interrupt();

#endif