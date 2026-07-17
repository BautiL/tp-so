#include "Io_Conexion.h"

int fd_cliente_Kernel = -1;

void conectarse_a_KernelScheduler(t_config* config, t_log* logger){
    
char* ip_kernel, *puerto_kernel;

//Busco ip y puerto en el archivo .config
ip_kernel = config_get_string_value(config, "IP_ESCUCHA_KERNEL_SCHEDULER");
puerto_kernel = config_get_string_value(config,"PUERTO_ESCUCHA_KERNEL_SCHEDULER");

//Inicio conexion en ese ip y puerto
fd_cliente_Kernel = crear_conexion(ip_kernel, puerto_kernel);
if (fd_cliente_Kernel == -1)
{
    log_error(logger, "No se pudo establecer conexion con el kernel Scheduler de ip: %s y puerto %s", ip_kernel, puerto_kernel);
    config_destroy(config);
    log_destroy(logger);
    abort();
}
log_info(logger, "## Conectado a Kernel Scheduler");

//Handshake 
if(cliente_Handshake(fd_cliente_Kernel, HANDSHAKE_IO, logger) == -1){
    log_error(logger,"Hanshake rechazado");
    limpiar_recursos(config, logger);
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

t_log* iniciar_logger(t_log_level level){
    t_log* nuevo_logger = log_create("Io.log", "Io", true, level);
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
    if (fd_cliente_Kernel != -1)
    {
        close(fd_cliente_Kernel);
    }
    
}