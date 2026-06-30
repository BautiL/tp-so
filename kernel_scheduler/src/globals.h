#ifndef GLOBALS_H
#define GLOBALS_H

#include <commons/log.h>
#include <stdbool.h>
#include <commons/config.h>
#include <utils/utils.h>

typedef enum{
    FIFO,
    RR,
    MULTINIVEL
} t_algoritmo_planificacion;

typedef struct{
    int socket;
    bool libre;
    int pid_ejecutando;
    int rafaga_id;
} t_cpu;

extern t_log* logger;
extern bool bsod_activado;
extern t_algoritmo_planificacion algoritmo_actual;
extern int quantum;
extern char** queues_algorithms;
extern int cantidad_colas;
extern bool queue_preemption;
extern int timeout;

void cargar_variables(t_config* config);

t_algoritmo_planificacion string_a_algoritmo(char* algoritmo);

extern t_list* lista_cpus;
extern pthread_mutex_t mutex_cpus;

t_cpu* buscar_cpu_por_pid(int pid);

bool existe_cpu_libre();

void enviar_interrupcion(t_cpu* cpu, int pid,op_code code);

#endif
