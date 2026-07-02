#include "Kernel_Conexion.h"
#include "planificador.h"
#include "estados.h"


int fd_servidor_kernel = -1;
int fd_cliente_kernel_Memory = -1;

//Lista de instancias de io
t_list* lista_io_stdin;
t_list* lista_io_stdout;
t_list* lista_io_sleep;

//Semaforos para las listas de io
pthread_mutex_t mutex_io_stdin = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_io_stdout = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_io_sleep = PTHREAD_MUTEX_INITIALIZER;

//Semaforo para ios disponibles
sem_t sem_io_stdin_disponible;
sem_t sem_io_stdout_disponible;
sem_t sem_io_sleep_disponible;

sem_t sem_memoria_disponible;

t_list* lista_cpus;
pthread_mutex_t mutex_cpus = PTHREAD_MUTEX_INITIALIZER;
sem_t cpus_libres;

t_list* procesos_creandose = NULL;
pthread_mutex_t mutex_procesos_creandose = PTHREAD_MUTEX_INITIALIZER;

// ===================== Helpers internos =====================
static t_pcb* buscar_pcb_por_pid(int pid, t_estado* estado){
    t_pcb* pcb = NULL;
    for(int i = 0; i < list_size(estado->procesos); i++){
        t_pcb* actual =list_get(estado->procesos,i);

        if(actual == NULL){
            continue;
        }
        if(actual->pid == pid){
            pcb = actual;
            break;
        }
    }
    return pcb;
}

static t_pcb* buscar_pcb_block_por_pid(int pid){
    return buscar_pcb_por_pid(pid, estado_block);
}

static t_pcb* buscar_pcb_exec_por_pid(int pid){
    return buscar_pcb_por_pid(pid, estado_exec);
}

static t_io* buscar_io_por_socket(t_list* listaIO, int socket_io){
    for(int i= 0 ; i < list_size(listaIO); i++){
        t_io* io = list_get(listaIO, i);

        if (io != NULL && io->socket == socket_io)
        {
            return io;
        }
    }
    return NULL;
}

static t_cpu* buscar_cpu_por_socket(int socket_cpu){
    for(int i= 0 ; i < list_size(lista_cpus); i++){
        t_cpu* cpu = list_get(lista_cpus, i);

        if (cpu != NULL && cpu->socket == socket_cpu)
        {
            return cpu;
        }
    }
    return NULL;
}

static void eliminar_cpu(t_cpu* cpu){
    pthread_mutex_lock(&mutex_cpus);
    bool removida = list_remove_element(lista_cpus,cpu);
    pthread_mutex_unlock(&mutex_cpus);

    if(removida){
        close(cpu->socket);
        free(cpu);
    }
}

static void liberar_io(tipo_io tipo,int socket_io){

    pthread_mutex_t* mutex = obtener_mutex_io(tipo);
    t_list* lista_io = obtener_lista_io(tipo);
    sem_t* sem_io = obtener_sem_io(tipo);

    t_io* io =  buscar_io_por_socket(lista_io,socket_io);
    pthread_mutex_lock(mutex);
    if(io != NULL){
        io->libre = true;
    }
    pthread_mutex_unlock(mutex);
    sem_post(sem_io);
}

static void limpiarPcb(t_pcb *pcb){
    free(pcb->cadena_Bytes); 
    pcb->cadena_Bytes= NULL;
    pcb->registro_direccion_fisica = 0;
    pcb->cantidad_de_Bytes = 0;
    pcb->milisegundos = 0;
    pcb->tipo_de_io = IO_NINGUNA;
    pcb->estado_de_bloqueo = NO_BLOCK;
    pcb->socket_io_asignada = -1;
}

static void procesar_respuesta_io(t_pcb* pcb,t_buffer* buffer){
    switch(pcb->tipo_de_io){
        case IO_STDIN: {
            int cantidadDeBytes;
            extraer_de_buffer(buffer,&cantidadDeBytes,sizeof(int));

            char* bytes =malloc(cantidadDeBytes);
            extraer_de_buffer(buffer,bytes,cantidadDeBytes);


            t_paquete* paquete = crear_paquete(ESCRITURA_MEMORIA);
            agregar_a_paquete(paquete,&(pcb->registro_direccion_fisica),sizeof(uint32_t));
            agregar_a_paquete(paquete, &cantidadDeBytes, sizeof(int));
            agregar_a_paquete(paquete, bytes,cantidadDeBytes);
            
            enviar_paquete(paquete, fd_cliente_kernel_Memory);
            
            free(bytes);
            eliminar_paquete(paquete);
            break;
        }
        case IO_SLEEP:
            break;
        case IO_STDOUT:
            break;
        case IO_NINGUNA:
            break;
    }
}

static void finalizar_io_pcb(t_pcb* pcb){

    limpiarPcb(pcb);
    pthread_mutex_lock(&mutex_block);
    estado_proceso estado_actual = pcb->estado;

    if (estado_actual == BLOCK)
    {
        pcb->estado = READY; //Para que el temporizador no lo suspenda
    }
    
    pthread_mutex_unlock(&mutex_block);

    if (pcb->estado == BLOCK)
    {
        mover_block_a_ready(pcb);
    }
    else if(pcb->estado == SUSP_BLOCK){
        mover_suspend_block_a_suspend_ready(pcb);
    }
}

static void manejar_fin_io(t_pcb *pcb, int socket_cliente,t_buffer* buffer){
    
    liberar_io(pcb->tipo_de_io, socket_cliente);

    procesar_respuesta_io(pcb, buffer);

    finalizar_io_pcb(pcb);
}

// ===================== Inicializacion de semaforos y listas de IO =====================
void inicializar_io_y_cpu_lists(){

    lista_io_stdin = list_create();
    lista_io_stdout = list_create();
    lista_io_sleep = list_create();
    lista_cpus = list_create();
    procesos_creandose = list_create();

    sem_init(&sem_io_stdin_disponible, 0, 0);
    sem_init(&sem_io_stdout_disponible, 0, 0);
    sem_init(&sem_io_sleep_disponible, 0, 0);
    sem_init(&cpus_libres, 0, 0);
    sem_init(&sem_memoria_disponible,0,0);
}
// ===================== Conexion con Kernel Memory =====================

t_pcb* remover_pcb_por_pid(t_list* lista, int pid)
{
    for(int i = 0; i < list_size(lista); i++)
    {
        t_pcb* pcb = list_get(lista, i);
        if(pcb->pid == pid)
        {
            return list_remove(lista, i);
        }
    }
    return NULL;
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
            case MEMORIA_CORRUPTA:{
                bsod_activado = true;
                manejar_bsod();
                break;
            }
            case LECTURA_OK:{
                t_buffer* buffer = recibir_buffer(fd_cliente_kernel_Memory);
                
                int pid;
                memcpy(&pid, buffer->stream, sizeof(int));
                t_pcb* pcb = buscar_pcb_block_por_pid(pid);
                
                t_paquete* paquete = crear_paquete(EJECUTAR_IO);
                agregar_a_paquete(paquete,buffer->stream,buffer->size);

                enviar_paquete(paquete, pcb->socket_io_asignada);
                eliminar_paquete(paquete);
                eliminar_buffer(buffer);
                break;
            }
            case PROCESO_CREADO_OK:{
                t_buffer* buffer = recibir_buffer(fd_cliente_kernel_Memory);
                int pid;
                extraer_de_buffer(buffer, &pid, sizeof(int));

                t_pcb* pcb = remover_pcb_por_pid(procesos_creandose, pid);
                agregar_a_new(pcb);
            }case MEMORIA_DISPONIBLE:{
                sem_post(&sem_memoria_disponible);
                break;

                t_buffer* buffer = recibir_buffer(fd_cliente_kernel_Memory);
                eliminar_buffer(buffer);
            }
            case DESUSPENSION_OK:{
                t_buffer* buffer = recibir_buffer(fd_cliente_kernel_Memory);
                int pid;
                extraer_de_buffer(buffer, &pid, sizeof(int));
                t_pcb* pcb = buscar_pcb_exec_por_pid(pid);

                mover_suspend_ready_a_ready(pcb);

                sem_post(&sem_memoria_disponible);
                
                eliminar_buffer(buffer);
                break;
            }
            case DESUSPENCION_NO:{
                //No desuspende el proceso actual ni tampoco 
                //activa el mediano plazo, hasta que no vuelva 
                //a haber un evento de memoria disponible
                t_buffer* buffer = recibir_buffer(fd_cliente_kernel_Memory);
                eliminar_buffer(buffer);
                break;
            }
            default:
                log_warning(logger,"Operacion desconocida de Memory");
                break;
        }
    }
    return NULL;
}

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

// ===================== Atencion de clientes =====================

//Handlers para mejorar la funcion atender cliente
static void handle_handshake_io(int socket_cliente){
            int handshakeIo = HANDSHAKE_OK;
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
                case IO_NINGUNA:
                    break;
            }
}

static void handle_fin_io(int socket_cliente){
    t_buffer* buffer = recibir_buffer(socket_cliente);
            int pid;
            extraer_de_buffer(buffer, &pid, sizeof(int));
            
            //Buscar el pcb bloqueado
            t_pcb* pcb = buscar_pcb_block_por_pid(pid);

            if (pcb == NULL)
            {
                log_error(logger, "No se encontro el pcb para el pid %d", pid);
                eliminar_buffer(buffer);
                return;
            }
            manejar_fin_io(pcb, socket_cliente, buffer);
            eliminar_buffer(buffer);
}

static void handle_handshake_cpu(int socket_cliente){
    int handshakeCpu = 1;
    log_info(logger, "## CPU %d Conectada", socket_cliente);

            send(socket_cliente, &handshakeCpu, sizeof(int),0);
            t_cpu* cpu = malloc(sizeof(t_cpu));

            cpu->socket = socket_cliente;
            cpu->libre = true;
            cpu->pid_ejecutando = -1;
            cpu->rafaga_id = 0;

            pthread_mutex_lock(&mutex_cpus);
            list_add(lista_cpus,cpu);
            pthread_mutex_unlock(&mutex_cpus);
            sem_post(&cpus_libres); 
}

static void handle_proceso_desalojado(int socket_cliente){
    t_buffer* buffer = recibir_buffer(socket_cliente);
    t_motivo_desalojo motivo;
    extraer_de_buffer(buffer, &motivo, sizeof(t_motivo_desalojo));
    int pid;
    extraer_de_buffer(buffer, &pid, sizeof(int));

    switch (motivo)
    {
    case DESALOJO_POR_FIN_DE_QUANTUM:{
        t_pcb* pcb = buscar_pcb_exec_por_pid(pid);
        

        mover_exec_a_ready(pcb);
        liberar_cpu(socket_cliente);
        eliminar_buffer(buffer);
        break;
    }
    case DESALOJO_POR_PRIORIDAD:{
        t_pcb* pcb = buscar_pcb_exec_por_pid(pid);

        mover_exec_a_ready(pcb);
        liberar_cpu(socket_cliente);
        eliminar_buffer(buffer);
        break;
    }
    case DESALOJO_POR_COMPACTACION:{
        //TODO
        break;
    }
    default:
        break;
    }
}

static void handle_syscall(int socket_cliente){
    t_buffer* buffer = recibir_buffer(socket_cliente);
    t_syscalls syscall;
    extraer_de_buffer(buffer, &syscall, sizeof(t_syscalls));

    int pid;
    extraer_de_buffer(buffer, &pid, sizeof(int));

    t_pcb* pcb = buscar_pcb_exec_por_pid(pid);

    switch (syscall)
    {
    case MUTEX_CREATE:{
        break;
    }
    case MUTEX_LOCK:{
        break;
    }
    case MUTEX_UNLOCK:{
        break;
    }
    case MEM_ALLOC:{
        int id_segmento, tamanio;
        extraer_de_buffer(buffer, &id_segmento, sizeof(int));
        extraer_de_buffer(buffer, &tamanio, sizeof(int));

        t_paquete* a_enviar = crear_paquete(CREAR_SEGMENTO);
        agregar_a_paquete(a_enviar, &pid, sizeof(int));
        agregar_a_paquete(a_enviar, &id_segmento, sizeof(int));
        agregar_a_paquete(a_enviar, &tamanio, sizeof(int));

        enviar_paquete(a_enviar,fd_cliente_kernel_Memory);
        enviar_proceso_a_cpu(socket_cliente, pcb);
        eliminar_paquete(a_enviar);
        eliminar_buffer(buffer);
        
        break;
    }
    case MEM_FREE:{
        int id_segmento;
        extraer_de_buffer(buffer, &id_segmento, sizeof(int));

        t_paquete* a_enviar = crear_paquete(ELIMINAR_SEGMENTO);
        agregar_a_paquete(a_enviar, &pid, sizeof(int));
        agregar_a_paquete(a_enviar, &id_segmento, sizeof(int));

        enviar_paquete(a_enviar,fd_cliente_kernel_Memory);
        enviar_proceso_a_cpu(socket_cliente, pcb);
        eliminar_paquete(a_enviar);
        eliminar_buffer(buffer);
        break;
    }
    case SLEEP:{
        int milisegundos;
        extraer_de_buffer(buffer, &milisegundos, sizeof(int));
        
        pcb->milisegundos = milisegundos;
        pcb->tipo_de_io = IO_SLEEP;
        pcb->estado_de_bloqueo = BLOCK_ESPERANDO_IO;

        mover_exec_a_block(pcb);

        liberar_cpu(socket_cliente);
        eliminar_buffer(buffer);
        break;
    }
    case STDIN:{
        int cantidadBytes;
        uint32_t direccion;

        extraer_de_buffer(buffer,&cantidadBytes,sizeof(int));
        extraer_de_buffer(buffer,&direccion,sizeof(uint32_t));

        pcb->cantidad_de_Bytes = cantidadBytes;
        pcb->registro_direccion_fisica = direccion;
        pcb->tipo_de_io = IO_STDIN;
        pcb->estado_de_bloqueo = BLOCK_ESPERANDO_IO;

        mover_exec_a_block(pcb);

        liberar_cpu(socket_cliente);
        eliminar_buffer(buffer);
        break;
    }
    case STDOUT:{
        int cantidadBytes;
        uint32_t direccion;

        extraer_de_buffer(buffer,&cantidadBytes,sizeof(int));
        extraer_de_buffer(buffer,&direccion,sizeof(uint32_t));

        pcb->cantidad_de_Bytes = cantidadBytes;
        pcb->registro_direccion_fisica = direccion;
        pcb->tipo_de_io = IO_STDOUT;
        pcb->estado_de_bloqueo = BLOCK_ESPERANDO_IO;

        mover_exec_a_block(pcb);
        
        liberar_cpu(socket_cliente);
        eliminar_buffer(buffer);
        break;
    }
    case INIT_PROC:{
        char* path; 
        int prioridad;
        int pidNuevoProceso = pid_counter++;

        path = extraer_string_de_buffer(buffer);
        extraer_de_buffer(buffer, &prioridad, sizeof(int));
        inicializar_creacion_de_proceso(pidNuevoProceso, prioridad, path);
        mover_exec_a_ready(pcb);
        liberar_cpu(socket_cliente);
        eliminar_buffer(buffer);
        break;
    }
    case EXIT:{
        mover_exec_a_exit(pcb);
        t_paquete* paquete = crear_paquete(FINALIZAR_PROCESO);
        agregar_a_paquete(paquete, &pid, sizeof(int));
        enviar_paquete(paquete, fd_cliente_kernel_Memory);
        eliminar_paquete(paquete);
        liberar_cpu(socket_cliente);
        eliminar_buffer(buffer);
        break;
    }
    default:
        break;
    }

}

void *atender_cliente(void* args){
    
    t_args* data = (t_args*) args;
    int socket_cliente = data->socket;
    free(args);

    while(1){
        if (bsod_activado){break;}

        op_code cod_op;

        if(recv(socket_cliente, &cod_op, sizeof(op_code), MSG_WAITALL) <= 0 ){
            log_warning(logger, "Un modulo se desconectó.");
            //Eliminar de la lista de io si se desconecta una io. TODO
            t_cpu* cpu = buscar_cpu_por_socket(socket_cliente);
            if (cpu != NULL)
            {
                if (cpu->pid_ejecutando != -1)
                {
                    t_pcb * pcb = buscar_pcb_exec_por_pid(cpu->pid_ejecutando);
                    if (pcb!= NULL)
                    {
                        mover_exec_a_ready(pcb);
                    }
                }
                eliminar_cpu(cpu);
            }
            break;
        }

        switch (cod_op)
        {
            case HANDSHAKE_CPU:{
                handle_handshake_cpu(socket_cliente);
                break;
            }
            case HANDSHAKE_IO: {
                handle_handshake_io(socket_cliente);
                break;
            }
            case IO_FINALIZO:{
                handle_fin_io(socket_cliente);
                break;
            }
            case PROCESO_DESALOJADO:{
                handle_proceso_desalojado(socket_cliente);
                break;
            }
            case SYSCALL:{
                handle_syscall(socket_cliente);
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