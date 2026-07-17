#include "Swap_Conexion.h"

int fd_cliente_KernelMemory = -1;

void conectarse_a_KernelMemory(t_config* config, t_log* logger){
    
    char* ip_kernelMemory, *puerto_kernelMemory;

    //Busco ip y puerto en el archivo .config
    ip_kernelMemory = config_get_string_value(config, "IP_ESCUCHA_KERNEL_MEMORY");
    puerto_kernelMemory = config_get_string_value(config,"PUERTO_ESCUCHA_KERNEL_MEMORY");

    //Inicio conexion en ese ip y puerto
    fd_cliente_KernelMemory = crear_conexion(ip_kernelMemory, puerto_kernelMemory);
    if (fd_cliente_KernelMemory == -1)
    {
        log_error(logger, "No se pudo establecer conexion con el kernel Memory de ip: %s y puerto %s", ip_kernelMemory, puerto_kernelMemory);
        config_destroy(config);
        log_destroy(logger);
        abort();
    }
    log_info(logger, "## Conectado a Kernel Memory");

    //Handshake 
    if(cliente_Handshake(fd_cliente_KernelMemory, HANDSHAKE_SWAP, logger) == -1){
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

t_log* iniciar_logger(void){
    t_log* nuevo_logger = log_create("Swap.log", "Swap", true, LOG_LEVEL_INFO);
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
    if (fd_cliente_KernelMemory != -1)
    {
        close(fd_cliente_KernelMemory);
    }
    
}