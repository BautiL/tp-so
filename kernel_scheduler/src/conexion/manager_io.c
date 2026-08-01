#include "manager_io.h"
#include "./globals.h"
#include "proceso/estados.h"
#include "conexion/conexion.h"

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

void inicializar_io(){
    lista_io_stdin = list_create();
    lista_io_stdout = list_create();
    lista_io_sleep = list_create();

    sem_init(&sem_io_stdin_disponible, 0, 0);
    sem_init(&sem_io_stdout_disponible, 0, 0);
    sem_init(&sem_io_sleep_disponible, 0, 0);
}

void procesar_respuesta_io(t_pcb* pcb,t_buffer* buffer){
    switch(pcb->tipo_de_io){
        case IO_STDIN: {
            int cantidadDeBytes;
            extraer_de_buffer(buffer, &cantidadDeBytes, sizeof(int));

            char* bytes = malloc(cantidadDeBytes);
            extraer_de_buffer(buffer, bytes, cantidadDeBytes);

            t_paquete* paquete = crear_paquete(ESCRITURA_MEMORIA);
            agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));
            agregar_a_paquete(paquete, &(pcb->registro_direccion_logica), sizeof(uint32_t));
            agregar_a_paquete(paquete, &cantidadDeBytes, sizeof(int));
            agregar_a_paquete(paquete, bytes, cantidadDeBytes);
            
            esperar_si_compactando();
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

//HELPER

static void limpiarPcb(t_pcb *pcb){
    pthread_mutex_lock(&(pcb->mutex_pcb));
    free(pcb->cadena_Bytes); 
    pcb->cadena_Bytes= NULL;
    pcb->registro_direccion_logica = 0;
    pcb->cantidad_de_Bytes = 0;
    pcb->milisegundos = 0;
    pcb->tipo_de_io = IO_NINGUNA;
    pcb->estado_de_bloqueo = NO_BLOCK;
    pcb->socket_io_asignada = -1;
    pthread_mutex_unlock(&(pcb->mutex_pcb));
}

void finalizar_io_pcb(t_pcb* pcb)
{
    limpiarPcb(pcb);

    pthread_mutex_lock(&mutex_block);

    log_info(logger, "## (%d) finalizó IO y pasa a READY / SUSP. READY", pcb->pid);
    estado_proceso estado_actual = pcb->estado;

     if (estado_actual == BLOCK)
    {
        pcb->suspension_cancelada = true;
    }

    pthread_mutex_unlock(&mutex_block);

    if (estado_actual == BLOCK)
    {
        mover_block_a_ready(pcb);
    }
    else if (estado_actual == SUSP_BLOCK)
    {
        mover_suspend_block_a_suspend_ready(pcb);
    }
}

void manejar_fin_io(t_pcb *pcb, int socket_cliente,t_buffer* buffer){
    
    liberar_io(pcb->tipo_de_io, socket_cliente);

    procesar_respuesta_io(pcb, buffer);

    if (pcb->tipo_de_io != IO_STDIN) {
        finalizar_io_pcb(pcb);
    }
}

t_io* buscar_io_por_socket(t_list* listaIO, int socket_io){
    for(int i= 0 ; i < list_size(listaIO); i++){
        t_io* io = list_get(listaIO, i);

        if (io != NULL && io->socket == socket_io)
        {
            return io;
        }
    }
    return NULL;
}

//======================GESTION DE ESTADO BLOQUEADO==========================
t_list* obtener_lista_io(tipo_io tipo) {
    switch (tipo) {
    case IO_STDIN:
        return lista_io_stdin;
    case IO_STDOUT:
        return lista_io_stdout;
    case IO_SLEEP:
        return lista_io_sleep;
    default:
        return NULL;
    }
}

pthread_mutex_t* obtener_mutex_io(tipo_io tipo) {
    switch (tipo) {
    case IO_STDIN:
        return &mutex_io_stdin;
    case IO_STDOUT:
        return &mutex_io_stdout;
    case IO_SLEEP:
        return &mutex_io_sleep;
    default:
        return NULL;
    }
}

sem_t* obtener_sem_io(tipo_io tipo) {
    switch (tipo) {
    case IO_STDIN:
        return &sem_io_stdin_disponible;
    case IO_STDOUT:
        return &sem_io_stdout_disponible;
    case IO_SLEEP:
        return &sem_io_sleep_disponible;
    default:
        return NULL;
    }
}

static bool io_libre(void* ptr) {
    t_io* actual = ptr;
    return actual->libre;
}

static t_pcb* obtener_siguiente_bloqueado_por_tipo_io(tipo_io tipo){
    t_pcb* encontrado = NULL;

    pthread_mutex_lock(&mutex_block);
    int size = list_size(estado_block->procesos);
    t_pcb** copia = malloc(sizeof(t_pcb*) * size);
    for (int i = 0; i < size; i++) {
        copia[i] = list_get(estado_block->procesos, i);
    }
    pthread_mutex_unlock(&mutex_block);

    for (int i = 0; i < size && encontrado == NULL; i++) {
        t_pcb* candidato = copia[i];
        if (candidato == NULL) continue;

        pthread_mutex_lock(&(candidato->mutex_pcb));
        bool coincide = (candidato->tipo_de_io == tipo && candidato->estado_de_bloqueo == BLOCK_ESPERANDO_IO);
        if (coincide) {
            candidato->estado_de_bloqueo = BLOCK_EJECUTANDO_IO;
        }
        pthread_mutex_unlock(&(candidato->mutex_pcb));

        if (coincide) {
            encontrado = candidato;
        }
    }

    free(copia);
    return encontrado;
}



void* gestionar_io(void* arg){
    
    tipo_io tipo = *((tipo_io*)arg);
    sem_t* sem_io = obtener_sem_io(tipo);
    pthread_mutex_t* mutex_io = obtener_mutex_io(tipo);
    t_list* lista_io = obtener_lista_io(tipo);

    while(1){
        pthread_mutex_lock(&mutex_bsod);
        if(bsod_activado){
            pthread_mutex_unlock(&mutex_bsod);
            break;
        }
        pthread_mutex_unlock(&mutex_bsod);
        
        if (tipo == IO_SLEEP) {
            sem_wait(&procesosBlockeadosPorIO_Sleep);
        } else if (tipo == IO_STDIN) {
            sem_wait(&procesosBlockeadosPorIO_Stdin);
        } else if (tipo == IO_STDOUT) {
            sem_wait(&procesosBlockeadosPorIO_Stdout);
        }else {
            usleep(100000);
            continue;
        }

        t_pcb* pcb = obtener_siguiente_bloqueado_por_tipo_io(tipo);
        
        if(pcb == NULL){
            if (tipo == IO_SLEEP) sem_post(&procesosBlockeadosPorIO_Sleep);
            else if (tipo == IO_STDIN) sem_post(&procesosBlockeadosPorIO_Stdin);
            else if (tipo == IO_STDOUT) sem_post(&procesosBlockeadosPorIO_Stdout);
            usleep(10000);
            continue;
        }

        sem_wait(sem_io);

        pthread_mutex_lock(mutex_io);
        t_io* io = list_find(lista_io,io_libre);
        io->libre = false;
        pthread_mutex_unlock(mutex_io);

        pcb->socket_io_asignada = io->socket;

        t_paquete* a_enviar =  crear_paquete(EJECUTAR_IO);
        agregar_a_paquete(a_enviar, &(pcb->pid), sizeof(int));
        switch (tipo)
        {
        case IO_SLEEP:
            pthread_mutex_lock(&(pcb->mutex_pcb));
            agregar_a_paquete(a_enviar, &(pcb->milisegundos), sizeof(int));
            pthread_mutex_unlock(&(pcb->mutex_pcb));
            enviar_paquete(a_enviar,io->socket);
            eliminar_paquete(a_enviar);
            break;
        case IO_STDIN:
            pthread_mutex_lock(&(pcb->mutex_pcb));
            agregar_a_paquete(a_enviar, &(pcb->cantidad_de_Bytes), sizeof(int));
            pthread_mutex_unlock(&(pcb->mutex_pcb));
            enviar_paquete(a_enviar, io->socket);
            eliminar_paquete(a_enviar);
            break;
        case IO_STDOUT:
            t_paquete* memoria= crear_paquete(LECTURA_MEMORIA);
            pthread_mutex_lock(&(pcb->mutex_pcb));
            agregar_a_paquete(memoria, &(pcb->pid), sizeof(int)); //[pid][direccion][cantidadBytes]
            agregar_a_paquete(memoria,&(pcb->registro_direccion_logica), sizeof(uint32_t));
            agregar_a_paquete(memoria, &(pcb->cantidad_de_Bytes), sizeof(int));
            pthread_mutex_unlock(&(pcb->mutex_pcb));
            esperar_si_compactando();
            enviar_paquete(memoria, fd_cliente_kernel_Memory);
            
            eliminar_paquete(memoria);
            eliminar_paquete(a_enviar);
            break;
        default:
            break;
        }
    }
    return NULL;
}

void inicializarGestionDeBlockeadosPorIO(){

    pthread_t hilo_sleep;
    pthread_t hilo_stdin;
    pthread_t hilo_stdout;

    static tipo_io sleep_tipo = IO_SLEEP;
    static tipo_io stdin_tipo = IO_STDIN;
    static tipo_io stdout_tipo = IO_STDOUT;

    pthread_create(&hilo_sleep,NULL,gestionar_io,&sleep_tipo);

    pthread_create(&hilo_stdin,NULL,gestionar_io,&stdin_tipo);

    pthread_create(&hilo_stdout,NULL,gestionar_io,&stdout_tipo);

    pthread_detach(hilo_sleep);
    pthread_detach(hilo_stdin);
    pthread_detach(hilo_stdout);
}

void liberar_io(tipo_io tipo,int socket_io){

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