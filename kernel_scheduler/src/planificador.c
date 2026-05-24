#include "planificador.h"
#include "estados.h"
#include "Kernel_Conexion.h"
#include "globals.h"
#include <commons/collections/list.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>

int pid_counter = 1;

t_pcb* crear_pcb(int pid, int prioridad){
    t_pcb* pcb = malloc(sizeof(t_pcb));
    pcb->pid = pid;
    pcb->prioridad = prioridad;
    pcb->prioridad_original = prioridad;
    pcb->cantidad_de_Bytes = 0;
    pcb->milisegundos = 0;
    pcb->cadena_Bytes = NULL;
    pcb->tipo = IO_NINGUNA;
    pcb->estado = NEW;
    agregar_a_new(pcb);
    return pcb;
}

//=================PLANIFICADOR LARGO PLAZO=========================
void* planificador_largo_plazo(void* arg){
    (void)arg;
    while(1){
        sem_wait(&procesosEnNew);
        if (bsod_activado)
        {
            break;
        }
        pthread_mutex_lock(&mutex_new);
        t_pcb* pcb = list_get(estado_new->procesos,0);
        pthread_mutex_unlock(&mutex_new);
        mover_new_a_ready(pcb);
    }
    return NULL;
}

void manejar_bsod(){
    log_error(logger, "BSOD: SE DETECTO CORRUPCION DE MEMORIA");

    mover_todos_a_exit(estado_new);
    mover_todos_a_exit(estado_ready);
    mover_todos_a_exit(estado_exec);
    mover_todos_a_exit(estado_block);

    pthread_mutex_lock(&mutex_pcb_en_io_list);

    while(!list_is_empty(lista_de_pcbs_en_io)){
        t_pcb* pcb =list_remove(lista_de_pcbs_en_io,0);
        mover_a_exit_desde_estado(pcb, pcb->estado);
    }
    pthread_mutex_unlock(&mutex_pcb_en_io_list);

    exit(EXIT_FAILURE);
}

void inicializarPlanificadorLargoPlazo() {
    pthread_t hiloPlanificador;
    pthread_create(&hiloPlanificador, NULL, planificador_largo_plazo, NULL);
    pthread_detach(hiloPlanificador);
}


/*
// ================= VARIABLES GLOBALES =================

t_list* cola_ready;
t_list* lista_cpus;

int pid_counter = 1;

// ================= INIT =================

void inicializar_planificador(void) {
    cola_ready = list_create();
    lista_cpus = list_create();
}

// ================= PROCESO =================

t_pcb* crear_pcb(int pid, int prioridad) {
    t_pcb* pcb = malloc(sizeof(t_pcb));
    pcb->pid = pid;
    pcb->prioridad = prioridad;
    pcb->prioridad_original = prioridad;
    pcb->cantidad_de_Bytes = 0;
    pcb->milisegundos = 0;
    pcb->cadena_Bytes = NULL;
    pcb->tipo = IO_NINGUNA;
    pcb->estado = NEW;
    return pcb;
}

void pasar_a_ready(t_pcb* pcb) {
    pcb->estado = READY;
    list_add(cola_ready, pcb);

    log_info(logger, "## (%d) Pasa del estado NEW al estado READY", pcb->pid);
}

void crear_proceso_inicial(char* path) {
    t_pcb* pcb = crear_pcb(0, 0);

    log_info(logger, "## (0) Se crea el proceso - Estado: NEW");

    pasar_a_ready(pcb);
}

// ================= CPU =================

void agregar_cpu(int socket) {
    list_add(lista_cpus, (void*)(long)socket);
}

// ================= ENVIO =================

void enviar_proceso_a_cpu(int cpu_socket, t_pcb* pcb) {
    // ACA después vas a serializar
    // Por ahora solo simulamos

    log_info(logger, "## (%d) Enviado a CPU %d", pcb->pid, cpu_socket);
}

// ================= PLANIFICADOR =================

void* planificador_fifo(void* arg) {

    while(1) {

        if(!list_is_empty(cola_ready) && !list_is_empty(lista_cpus)) {

            t_pcb* pcb = list_remove(cola_ready, 0);
            int cpu_socket = (int)(long) list_get(lista_cpus, 0);

            pcb->estado = EXEC;

            log_info(logger, "## (%d) Pasa del estado READY al estado EXEC", pcb->pid);

            enviar_proceso_a_cpu(cpu_socket, pcb);
        }

        usleep(10000);
    }

    return NULL;
}

void iniciar_planificador() {
    pthread_t hilo;
    pthread_create(&hilo, NULL, planificador_fifo, NULL);
    pthread_detach(hilo);
}

*/

//======================GESTION DE ESTADO BLOQUEADO==========================
static t_list* obtener_lista_io(tipo_io tipo) {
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

static pthread_mutex_t* obtener_mutex_io(tipo_io tipo) {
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

static sem_t* obtener_sem_io(tipo_io tipo) {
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

static t_pcb* obtener_siguiente_bloqueado_io(void) {
    t_pcb* pcb = NULL;

    pthread_mutex_lock(&mutex_block);
    for (int i = 0; i < list_size(estado_block->procesos); i++) {
        t_pcb* candidato = list_get(estado_block->procesos, i);
        if (candidato != NULL && candidato->tipo != IO_NINGUNA) {
            pcb = list_remove(estado_block->procesos, i);
            break;
        }
    }
    pthread_mutex_unlock(&mutex_block);

    return pcb;
}

void* gestionarBlockeadosPorIO(void* arg){
(void)arg;

    while(1){
        sem_wait(&procesosBlockeados);
        if(bsod_activado){
            break;
        }
        //remueve el pcb de la lista si tiene alguna io 
        t_pcb* pcb = obtener_siguiente_bloqueado_io();
        if (pcb == NULL) {
            sem_post(&procesosBlockeados);
            usleep(10000);
            continue;
        }
        
        //Buscar el tipo de io que necesita el pcb
        tipo_io tipo = pcb->tipo;
        
        //Busco los semaforos, de acuerdo al tipo (stdin,stdout,sleep)
        sem_t* sem_io = obtener_sem_io(tipo);
        pthread_mutex_t* sem_mutex = obtener_mutex_io(tipo);

        //Obtengo la lista de io correspondiente al io que necesito (SLEEP, STDIN, STDOUT)
        t_list* lista_de_io = obtener_lista_io(tipo);

        //Si hay alguna io del tipo que necesito entro al wait, sino se queda esperando a que se conecte, o se libere alguna io 
        //del tipo que necesito
        sem_wait(sem_io);
        
        pthread_mutex_lock(sem_mutex);
        //Busco la io libre (si entro hasta aca significa que almenos hay 1 io libre del tipo que necesito)
        t_io* io = list_find(lista_de_io, io_libre);
        //La marco como ocupada
        io->libre = false;
        pthread_mutex_unlock(sem_mutex);

        //ENVIO EL Pcb A LA IO solo PID y EL PARAMETRO QUE NECESITO PARA COMPLETAR LA IO
        //En este paso el pcb se agrega a una lista pcb en IO, para poder mandar a ready una vez que regrese la respuesta de la io 

        t_paquete* a_enviar =  crear_paquete(EJECUTAR_IO);
        agregar_a_paquete(a_enviar, &(pcb->pid), sizeof(int));
        switch (tipo)
        {
        case IO_SLEEP:
            agregar_a_paquete(a_enviar, &(pcb->milisegundos), sizeof(int));
            enviar_paquete(a_enviar,io->socket);
            eliminar_paquete(a_enviar);
            break;
        case IO_STDIN:
            agregar_a_paquete(a_enviar, &(pcb->cantidad_de_Bytes), sizeof(int));
            enviar_paquete(a_enviar, io->socket);
            eliminar_paquete(a_enviar);
            break;
        case IO_STDOUT:
            int size= strlen(pcb->cadena_Bytes)+1;
            agregar_a_paquete(a_enviar, &size, sizeof(int));
            agregar_a_paquete(a_enviar, pcb->cadena_Bytes, size);
            enviar_paquete(a_enviar, io->socket);
            eliminar_paquete(a_enviar);
            break;
        default:
            break;
        }
        //Una vez que ya esta en io lo guardo en la lista
        pthread_mutex_lock(&mutex_pcb_en_io_list);
        list_add(lista_de_pcbs_en_io, pcb);
        pthread_mutex_unlock(&mutex_pcb_en_io_list);
    }
}

void inicializarGestionDeBlockeadosPorIO() {
    pthread_t hilo;
    pthread_create(&hilo, NULL, gestionarBlockeadosPorIO, NULL);
    pthread_detach(hilo);
}

void finalizar_proceso(int pid) {

    printf("Finalizando proceso %d\n", pid);

}

void liberar_cpu(int socket_cpu) {

    printf("Liberando CPU %d\n", socket_cpu);

}