#ifndef KERNEL_CONEXION
#define KERNEL_CONEXION

#include <utils/utils.h>
#include<stdio.h>
#include<stdlib.h>
#include<pthread.h>

#include<commons/log.h>
#include<commons/config.h>

typedef struct {
    int socket;
    t_log* logger;
} t_args;


void conectarse_a_KernelMemory(t_config* config, t_log* logger);

void iniciar_servidor_Kernel(t_config* config, t_log* logger);

void *atender_cliente(void* socket_ptr);

void limpiar_recursos(t_config *config, t_log *logger);

t_config* iniciar_config(char* path_config);

t_log* iniciar_logger(void);

#endif
