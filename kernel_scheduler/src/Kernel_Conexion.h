#ifndef KERNEL_CONEXION
#define KERNEL_CONEXION

#include <utils/utils.h>
#include<stdio.h>
#include<stdlib.h>
#include<pthread.h>

#include<commons/log.h>
#include<commons/config.h>
#include <stdbool.h>

void inicializar_io_lists(void);

typedef struct {
    int socket;
    t_log* logger;
} t_args;

typedef struct {
    int socket;
    tipo_io tipo;
    bool libre;
} t_io;

extern t_list* lista_io_stdin;
extern t_list* lista_io_stdout;
extern t_list* lista_io_sleep;

extern pthread_mutex_t mutex_io_stdin;
extern pthread_mutex_t mutex_io_stdout;
extern pthread_mutex_t mutex_io_sleep;

void conectarse_a_KernelMemory(t_config* config, t_log* logger);

void iniciar_servidor_Kernel(t_config* config, t_log* logger);

void *atender_cliente(void* socket_ptr);

void limpiar_recursos(t_config *config, t_log *logger);

t_config* iniciar_config(char* path_config);

t_log* iniciar_logger(void);

#endif
