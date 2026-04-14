#include "Io_Conexion.h"

int conexion_kernel = -1;

void conectarse_a_KernelScheduler(t_config* config, t_log* logger){
    
char* ip_kernel, *puerto_kernel;

//Busco ip y puerto en el archivo .config
ip_kernel = config_get_string_value(config, "IP_KERNEL");
puerto_kernel = config_get_string_value(config,"PUERTO_KERNEL");

//Inicio conexion en ese ip y puerto
conexion_kernel = crear_conexion(ip_kernel, puerto_kernel);
if (conexion_kernel == -1)
{
    log_error(logger, "No se pudo establecer conexion con el kernel de ip: %s y puerto %s", ip_kernel, puerto_kernel);
    abort();
}
log_info(logger, "## Conectado a Kernel Scheduler");

//Handshake 
if(cliente_Handshake(conexion_kernel, HANDSHAKE_IO, logger) == -1){
    exit(EXIT_FAILURE);
}

}

t_config* iniciar_config(char* path_config){
    t_config* nuevo_config = config_create(path_config);
    if (nuevo_config == NULL)
    {
        printf("error al inicializar el config");
        exit(EXIT_FAILURE);
    }
    return nuevo_config;
}

t_log* iniciar_logger(void){
    t_log* nuevo_logger = log_create("Io.log", "Io", true, LOG_LEVEL_INFO);
    if(nuevo_logger == NULL){
        printf("error al inicializar el logger");
        exit(EXIT_FAILURE);
    }
    return nuevo_logger;
}

void limpiar_recursos(t_config* config, t_log* logger){
    if(config != NULL){
        config_destroy(config);
    }
    if (logger != NULL)
    {
        log_destroy(logger);
    }
    if (conexion_kernel != -1)
    {
        close(conexion_kernel);
    }
    
}