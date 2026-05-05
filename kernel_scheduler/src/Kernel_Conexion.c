#include "Kernel_Conexion.h"
#include "planificador.h"

int fd_servidor_kernel = -1;
int fd_cliente_kernel_Memory = -1;

void conectarse_a_KernelMemory(t_config* config, t_log* logger){
    char *ip_kernel_Memory = config_get_string_value(config,"IP_KERNEL_MEMORY");
    char *puerto_kernel_Memory =config_get_string_value(config,"PUERTO_KERNEL_MEMORY");

    fd_cliente_kernel_Memory = crear_conexion(ip_kernel_Memory,puerto_kernel_Memory);
    if (fd_cliente_kernel_Memory == -1)
    {
        log_error(logger, "No se pudo establecer conexion con el kernel Memory de ip:%s y puerto %s", ip_kernel_Memory, puerto_kernel_Memory);
        limpiar_recursos(config,logger);
        config_destroy(config);
    }
    
    log_info(logger, "## Conectado a Kernel Memory");

    if (cliente_Handshake(fd_cliente_kernel_Memory, HANDSHAKE_KERNEL_SCHEDULER, logger) == -1)
    {
        log_error(logger,"Hanshake rechazado");
        limpiar_recursos(config, logger);
    }
}

//No solo inicia el servidor, sino que tambian se queda escuchando

void iniciar_servidor_Kernel(t_config* config, t_log* logger){
    //Busco ip y puerto de escucha
    char *ip = config_get_string_value(config, "IP_ESCUCHA");
    char *puerto = config_get_string_value(config, "PUERTO_ESCUCHA");
    //inicio servidor en ese ip y en ese puerto 
    fd_servidor_kernel = iniciar_servidor(ip, puerto);
    //compruebo que se halla iniciado correctamente
    if (fd_servidor_kernel == -1)
    {
        log_error(logger, "Error al intentar iniciar el servidor del Kernel Scheduler");
        log_destroy(logger);
        exit(EXIT_FAILURE);
    }

    //While para aceptar conexiones
    while(1){
        int socket_cliente = accept(fd_servidor_kernel, NULL, NULL);

        if(socket_cliente >= 0){
            //Guarda en una variable diferente el socket_cliente
            t_args* args = malloc(sizeof(t_args));
            args->socket = socket_cliente;
            args->logger = logger;
            
            //Creo hilos, se atienden en atender_cliente
            pthread_t thread;
            pthread_create(&thread, NULL, atender_cliente, args);
            pthread_detach(thread);
        }
        else{
            log_error(logger, "Error al aceptar conexiones");
        }
    }
}

//implemento el handshake
void *atender_cliente(void* args){
    t_args* data = (t_args*) args;

    int socket_cliente = data->socket;
    t_log* logger = data->logger;
    
    op_code cod_op;

    free(args);

    if(recv(socket_cliente, &cod_op, sizeof(op_code), MSG_WAITALL) <= 0 ){
        log_warning(logger, "Un modulo se desconectó.");
    }
    int handshakeOk = 1;
    int handshakeIo = HANDSHAKE_OK;
    switch (cod_op)
    {
    case HANDSHAKE_CPU:
        log_info(logger, "## CPU %d Conectada", socket_cliente);
        send(socket_cliente, &handshakeOk, sizeof(int),0);

        agregar_cpu(socket_cliente);

        break;
    case HANDSHAKE_IO:
        log_info(logger,"## IO <ID IO> Conectada"); //TODO cambiar <ID IO>
        send(socket_cliente, &handshakeIo, sizeof(int),0);
        break;
    default:
        log_warning(logger,"Operación desconocida");
        break;
    }

}

void limpiar_recursos(t_config *config, t_log *logger){
    // Cerrar conexión con Kernel Memory
    if (fd_cliente_kernel_Memory != -1){
        close(fd_cliente_kernel_Memory);
        fd_cliente_kernel_Memory = -1;
    }

    // Cerrar servidor
    if (fd_servidor_kernel != -1){
        close(fd_servidor_kernel);
        fd_servidor_kernel = -1;
    }

    // Destruir config
    if (config != NULL){
        config_destroy(config);
    }

    // Destruir logger
    if (logger != NULL){
        log_destroy(logger);
    }

}

t_config* iniciar_config(char* path_config){
    printf("Abriendo config en: %s\n", path_config);

    t_config* nuevo_config = config_create(path_config);

    if (nuevo_config == NULL)
    {
        printf("ERROR: no se pudo abrir el config\n");
        exit(EXIT_FAILURE);
    }

    return nuevo_config;
}

t_log* iniciar_logger(void){
    t_log* nuevo_logger = log_create("Kernel_Scheduler.log", "Kernel_Scheduler", true, LOG_LEVEL_INFO);
    if(nuevo_logger == NULL){
        printf("error al inicializar el logger");
        exit(EXIT_FAILURE);
    }
    return nuevo_logger;
}