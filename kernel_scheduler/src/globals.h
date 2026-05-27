#ifndef LOGGER_H
#define LOGGER_H

#include <commons/log.h>
#include <stdbool.h>
#include <commons/config.h>
typedef enum{
    FIFO,
    RR,
    MULTINIVEL
} t_algoritmo_planificacion;

extern t_log* logger;
extern bool bsod_activado;
extern t_algoritmo_planificacion algoritmo_actual;
extern int quantum;

void cargar_variables(t_config* config);

#endif
