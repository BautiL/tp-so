#ifndef IO_CONEXION
#define IO_CONEXION

#include <utils/utils.h>
#include<stdio.h>
#include<stdlib.h>
#include<commons/log.h>
#include<commons/config.h>

void conectarse_a_KernelScheduler(t_config* config, t_log* logger);

t_log* iniciar_logger(void);
t_config* iniciar_config(char* path_config);

void limpiar_recursos(t_config* config, t_log* logger);


#endif /* IO_CONEXION */