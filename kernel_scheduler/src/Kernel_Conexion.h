#ifndef KERNEL_CONEXION_H
#define KERNEL_CONEXION_H

#include <utils/utils.h>
#include<pthread.h>
#include <semaphore.h>
#include<commons/log.h>
#include<commons/config.h>
#include <stdbool.h>
#include<commons/collections/list.h>
#include "pcb.h"

extern int fd_cliente_kernel_Memory;
typedef struct {
    int socket;
} t_args;
typedef struct {
    int socket;
    tipo_io tipo;
    bool libre;
} t_io;
typedef struct{
    int socket;
    bool libre;
    int pid_ejecutando;
} t_cpu;

//listas de cpus
extern t_list* lista_cpus;
extern pthread_mutex_t mutex_cpus;
extern sem_t cpus_libres;

//listas de io
extern t_list* lista_io_stdin;
extern t_list* lista_io_stdout;
extern t_list* lista_io_sleep;

extern pthread_mutex_t mutex_io_stdin;
extern pthread_mutex_t mutex_io_stdout;
extern pthread_mutex_t mutex_io_sleep;

extern sem_t sem_io_stdin_disponible;
extern sem_t sem_io_stdout_disponible;
extern sem_t sem_io_sleep_disponible;

void conectarse_a_KernelMemory(t_config* config);

void iniciar_servidor_Kernel(t_config* config);

void *atender_cliente(void* socket_ptr);

void limpiar_recursos(t_config *config);

void inicializar_io_y_cpu_lists();

t_config* iniciar_config(char* path_config);

t_log* iniciar_logger(void);

#endif
