#ifndef GLOBALS_H
#define GLOBALS_H

#include <commons/log.h>
#include <stdbool.h>
#include <commons/config.h>
#include <utils/utils.h>
#include <semaphore.h>

typedef enum{
    FIFO,
    RR,
    MULTINIVEL
} t_algoritmo_planificacion;

extern t_log* logger;
extern t_algoritmo_planificacion algoritmo_actual;
extern int quantum;
extern char** queues_algorithms;
extern int cantidad_colas;
extern bool queue_preemption;
extern int timeout;

//FLAGS GLOBALES
extern bool bsod_activado;
extern bool compactacion_activada;
extern sem_t sem_fin_compactacion;
extern bool confirmacion_compactacion_enviada;

void cargar_variables(t_config* config);
t_algoritmo_planificacion string_a_algoritmo(char* algoritmo);
void activar_compactacion();
void desactivar_compactacion();

#endif
