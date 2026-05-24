#include "Kernel_Conexion.h"
#include "planificador.h"
#include "estados.h"
#include "globals.h"

int fd_servidor_kernel = -1;
int fd_cliente_kernel_Memory = -1;

//Lista de instancias de io
t_list* lista_io_stdin;
t_list* lista_io_stdout;
t_list* lista_io_sleep;

//Lista para los pcb que no estan bloqueados ni en ready pero estan ejecutando en io
pthread_mutex_t mutex_pcb_en_io_list = PTHREAD_MUTEX_INITIALIZER;
t_list* lista_de_pcbs_en_io;

//Semaforos para las listas de io
pthread_mutex_t mutex_io_stdin = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_io_stdout = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_io_sleep = PTHREAD_MUTEX_INITIALIZER;

//Semaforo para ios disponibles
sem_t sem_io_stdin_disponible;
sem_t sem_io_stdout_disponible;
sem_t sem_io_sleep_disponible;

// ===================== Inicializacion de semaforos y listas de IO =====================
void inicializar_io_lists(){

    lista_io_stdin = list_create();
    lista_io_stdout = list_create();
    lista_io_sleep = list_create();
    lista_de_pcbs_en_io = list_create();

    sem_init(&sem_io_stdin_disponible, 0, 0);
    sem_init(&sem_io_stdout_disponible, 0, 0);
    sem_init(&sem_io_sleep_disponible, 0, 0);
}
// ===================== Conexion con Kernel Memory =====================
void conectarse_a_KernelMemory(t_config* config){
    char *ip_kernel_Memory = config_get_string_value(config,"IP_KERNEL_MEMORY");
    char *puerto_kernel_Memory =config_get_string_value(config,"PUERTO_KERNEL_MEMORY");

    fd_cliente_kernel_Memory = crear_conexion(ip_kernel_Memory,puerto_kernel_Memory);
    if (fd_cliente_kernel_Memory == -1)
    {
        log_error(logger,
            "No se pudo establecer conexion con el kernel Memory de ip:%s y puerto %s",
            ip_kernel_Memory,
            puerto_kernel_Memory);

        limpiar_recursos(config);

        exit(EXIT_FAILURE);
    }
    
    log_info(logger, "## Conectado a Kernel Memory");

    if (cliente_Handshake(fd_cliente_kernel_Memory, HANDSHAKE_KERNEL_SCHEDULER, logger) == -1)
    {
        log_error(logger,"Hanshake rechazado");
        limpiar_recursos(config);
        exit(EXIT_FAILURE);
    }
    
    pthread_t hilo_memory;
    pthread_create(&hilo_memory,NULL,escuchar_kernel_memory,NULL);
    pthread_detach(hilo_memory);    
}

void* escuchar_kernel_memory(void* arg){
    (void)arg;
    while(1){
        op_code cod_op;
        if(recv(fd_cliente_kernel_Memory,&cod_op,sizeof(op_code),MSG_WAITALL) <= 0){
            log_error(logger,"Kernel Memory desconectado");
            break;
        }
        switch(cod_op){
            case MEMORIA_CORRUPTA:
                bsod_activado = true;
                manejar_bsod();
                break;
            default:
                log_warning(logger,"Operacion desconocida de Memory");
                break;
        }
    }
    return NULL;
}

// ===================== Servidor del Kernel =====================
void iniciar_servidor_Kernel(t_config* config){
    //Busco ip y puerto de escucha
    char *ip = config_get_string_value(config, "IP_ESCUCHA");
    char *puerto = config_get_string_value(config, "PUERTO_ESCUCHA");
    //inicio servidor en ese ip y en ese puerto 
    fd_servidor_kernel = iniciar_servidor(ip, puerto);
    //compruebo que se halla iniciado correctamente
    if (fd_servidor_kernel == -1)
    {
        log_error(logger, "Error al intentar iniciar el servidor del Kernel Scheduler");
        exit(EXIT_FAILURE);
    }

    //While para aceptar conexiones
    while(1){
        int socket_cliente = accept(fd_servidor_kernel, NULL, NULL);

        if(socket_cliente >= 0){
            //Guarda en una variable diferente el socket_cliente
            t_args* args = malloc(sizeof(t_args));
            args->socket = socket_cliente;
            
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
// ===================== Helpers internos =====================
static t_pcb* buscar_y_remover_pcb_por_pid(int pidBuscado){
    for (int i = 0; i < list_size(lista_de_pcbs_en_io) ; i++)
    {
        t_pcb* pcb = list_get(lista_de_pcbs_en_io, i);

        if ((pcb->pid) == pidBuscado)
        {
            return list_remove(lista_de_pcbs_en_io, i);
        }
        
    }
   return NULL; 
}

static t_io* buscar_io_por_socket(t_list* listaIO, int socket_io){
    for(int i= 0 ; i < list_size(listaIO); i++){
        t_io* io = list_get(listaIO, i);

        if (io->socket == socket_io)
        {
            return io;
        }

    }
    return NULL;
}

static void limpiarPcb(t_pcb *pcb){
    free(pcb->cadena_Bytes); 
    pcb->cadena_Bytes= NULL;
    pcb->cantidad_de_Bytes = 0;
    pcb->milisegundos = 0;
    pcb->tipo = IO_NINGUNA; 
}

static void manejar_fin_io(t_pcb *pcb, int socket_cliente,t_buffer* buffer){
    t_io* io;
    switch (pcb->tipo)
    {
    case IO_SLEEP:
        
        //Libero la io
        pthread_mutex_lock(&mutex_io_sleep);
        io=buscar_io_por_socket(lista_io_sleep, socket_cliente);
        io->libre = true;
        pthread_mutex_unlock(&mutex_io_sleep);
        sem_post(&sem_io_sleep_disponible);
        
        //Limpio el pcb y lo mando a ready
        limpiarPcb(pcb);
        agregar_a_ready(pcb);
        break;
    case IO_STDIN:
        
        //Libero la io
        pthread_mutex_lock(&mutex_io_stdin);
        io=buscar_io_por_socket(lista_io_stdin, socket_cliente);
        io->libre = true;
        pthread_mutex_unlock(&mutex_io_stdin);
        sem_post(&sem_io_stdin_disponible);
        
        //Manejo el stdin
        int cantidadDeBytes;
        extraer_de_buffer(buffer, &cantidadDeBytes, sizeof(int));
        char* bytes = malloc(cantidadDeBytes);
        extraer_de_buffer(buffer, bytes, cantidadDeBytes);
        /*

            
            Aca deberia de mandar a kernel Memory lo que necesite para guardar en memoria la cadena;


        */
        free(bytes);
        //Limpio el pcb y lo mando a ready
        limpiarPcb(pcb);
        agregar_a_ready(pcb);
        break;
    case IO_STDOUT:
        
        //Libero la io
        pthread_mutex_lock(&mutex_io_stdout);
        io=buscar_io_por_socket(lista_io_stdout, socket_cliente);
        io->libre = true;
        pthread_mutex_unlock(&mutex_io_stdout);
        sem_post(&sem_io_stdout_disponible);
        
        //Limpio el pcb y lo mando a ready
        limpiarPcb(pcb);
        agregar_a_ready(pcb);
        break;
    }
}

// ===================== Atencion de clientes =====================
void *atender_cliente(void* args){
    t_args* data = (t_args*) args;

    int socket_cliente = data->socket;

    free(args);

    while(1){
        if (bsod_activado)
        {
            break;
        }
        op_code cod_op;

        if(recv(socket_cliente, &cod_op, sizeof(op_code), MSG_WAITALL) <= 0 ){
            log_warning(logger, "Un modulo se desconectó.");
            //Eliminar de la lista de io si se desconecta una io. TODO
            break;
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

        case HANDSHAKE_IO: {
            log_info(logger,"## IO Conectada");
            
            send(socket_cliente, &handshakeIo, sizeof(int),0);
            
            tipo_io tipo;
            recv(socket_cliente, &tipo, sizeof(tipo_io), MSG_WAITALL);

            t_io* nueva_io = malloc(sizeof(t_io));
            nueva_io->socket = socket_cliente;
            nueva_io->tipo = tipo;
            nueva_io->libre = true;
            
            switch(tipo){
                case IO_STDIN:
                    pthread_mutex_lock(&mutex_io_stdin);
                    list_add(lista_io_stdin, nueva_io);
                    pthread_mutex_unlock(&mutex_io_stdin);
                    sem_post(&sem_io_stdin_disponible);
                    break;
                case IO_STDOUT:
                    pthread_mutex_lock(&mutex_io_stdout);
                    list_add(lista_io_stdout, nueva_io);
                    pthread_mutex_unlock(&mutex_io_stdout);
                    sem_post(&sem_io_stdout_disponible);
                    break;
                case IO_SLEEP:
                    pthread_mutex_lock(&mutex_io_sleep);
                    list_add(lista_io_sleep, nueva_io);
                    pthread_mutex_unlock(&mutex_io_sleep);
                    sem_post(&sem_io_sleep_disponible);
                    break;
            }

            break;
        }
        case IO_FINALIZO:{
            t_buffer* buffer = recibir_buffer(socket_cliente);
            int pid;
            extraer_de_buffer(buffer, &pid, sizeof(int));
            
            //Buscar el pcb, que esta guardado en la lista de pcb en io
            t_pcb* pcb;
            pthread_mutex_lock(&mutex_pcb_en_io_list);
            pcb = buscar_y_remover_pcb_por_pid(pid);
            pthread_mutex_unlock(&mutex_pcb_en_io_list);

            if (pcb == NULL)
            {
                log_error(logger, "No se encontro el pcb para el pid %d", pid);
                eliminar_buffer(buffer);
                break;
            }
            manejar_fin_io(pcb, socket_cliente, buffer);
            eliminar_buffer(buffer);
            break;
        }
        case PROCESS_EXIT: {
            int pid;

            recv(socket_cliente, &pid, sizeof(int), MSG_WAITALL);

            finalizar_proceso(pid);

            liberar_cpu(socket_cliente);

            break;
        }
        
        default:
            log_warning(logger,"Operación desconocida");
            break;
        }
    }
    return NULL;
}
// ===================== Limpieza y utilidades =====================
void limpiar_recursos(t_config *config){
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