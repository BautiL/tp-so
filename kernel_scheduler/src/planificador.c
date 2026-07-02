#include "planificador.h"
#include "estados.h"
#include "Kernel_Conexion.h"
#include "globals.h"
#include <commons/collections/list.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>

int pid_counter = 0;
int usar_quantum = 0;

static void enviar_inicio_de_proceso_a_memoria(char* path, int pid){
    t_paquete* rutaInicial = crear_paquete(CREAR_PROCESO);
    agregar_a_paquete(rutaInicial, &pid, sizeof(int));
    int len = strlen(path) + 1;
    agregar_a_paquete(rutaInicial, &len, sizeof(int));
    agregar_a_paquete(rutaInicial, path, len);
    enviar_paquete(rutaInicial, fd_cliente_kernel_Memory);
    eliminar_paquete(rutaInicial);
}

void inicializar_creacion_de_proceso(int pid, int prioridad, char* path){
    if(algoritmo_actual == MULTINIVEL){
        if(prioridad < 0 || prioridad >= cantidad_colas){
            log_error(logger,"Prioridad invalida %d. Prioridad Maxima: %d",prioridad,cantidad_colas);
            return;
        }
    }
    t_pcb* pcb = crear_pcb(pid, prioridad);
    
    pthread_mutex_lock(&mutex_procesos_creandose);
    list_add(procesos_creandose, pcb);
    pthread_mutex_unlock(&mutex_procesos_creandose);

    enviar_inicio_de_proceso_a_memoria(path, pid);
}

t_pcb* crear_pcb(int pid, int prioridad){

t_pcb* pcb = malloc(sizeof(t_pcb));
    pcb->pid = pid;
    pcb->prioridad = prioridad;
    pcb->prioridad_original = prioridad;
    pcb->cantidad_de_Bytes = 0;
    pcb->milisegundos = 0;
    pcb->cadena_Bytes = NULL;
    pcb->tipo_de_io = IO_NINGUNA;
    pcb->estado_de_bloqueo = NO_BLOCK;
    pcb->tiempo_suspendido = 0;
    pcb->estado = NEW;
    return pcb;
}

void crear_proceso_inicial(char* path) {
    inicializar_creacion_de_proceso(0, 0, path);
    log_info(logger, "## (0) Se crea el proceso - Estado: NEW");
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
    mover_todos_a_exit(estado_suspend_ready);

    exit(EXIT_FAILURE);
}

void inicializarPlanificadorLargoPlazo() {
    pthread_t hiloPlanificador;
    pthread_create(&hiloPlanificador, NULL, planificador_largo_plazo, NULL);
    pthread_detach(hiloPlanificador);
}

//==============Planificador mediano plazo===============

//TODO ES EL QUE PASA DE SUSPEND_READY A READY LOS PROCESOS
static bool comparar_suspendidos_por_prioridad_y_por_tiempo(void* a, void* b){
    t_pcb* pcbA = (t_pcb*) a;
    t_pcb* pcbB = (t_pcb*) b;
    
    if (pcbA->prioridad != pcbB->prioridad)
    {
        return pcbA->prioridad < pcbB->prioridad;
    }

    return pcbA->tiempo_suspendido < pcbB->tiempo_suspendido;
}

static void intentar_desuspender(){

    pthread_mutex_lock(&mutex_suspend_ready);
    list_sort(estado_suspend_ready->procesos, comparar_suspendidos_por_prioridad_y_por_tiempo);
    pthread_mutex_unlock(&mutex_suspend_ready);

    t_pcb* pcbAdesuspender = list_get(estado_suspend_ready->procesos, 0);

    t_paquete* a_enviar = crear_paquete(DES_SUPENDER_PROCESO);
    agregar_a_paquete(a_enviar, &(pcbAdesuspender->pid), sizeof(int));
    enviar_paquete(a_enviar, fd_cliente_kernel_Memory);
    eliminar_paquete(a_enviar);

}

void* planificador_mediano_plazo(void* arg) {
    (void)arg;

    while (1) {
        // Esperar que haya memoria disponible
        sem_wait(&sem_memoria_disponible);

        if (bsod_activado) break;

        // Verificar si hay algo que desuspender antes de intentar
        pthread_mutex_lock(&mutex_suspend_ready);
        bool hay_suspendidos = !list_is_empty(estado_suspend_ready->procesos);
        pthread_mutex_unlock(&mutex_suspend_ready);

        if (!hay_suspendidos) {
            // No hay nadie suspendido, ignorar este evento de memoria
            continue;
        }
        intentar_desuspender();
    }

    return NULL;
}

void inicializarPlanificadorMedianoPlazo(){
    pthread_t hiloPlanificador;
    pthread_create(&hiloPlanificador, NULL, planificador_mediano_plazo, NULL);
    pthread_detach(hiloPlanificador);
}

//==============Planificador corto plazo=================
typedef struct {
    t_cpu* cpu;
    int pid;
    int rafaga_id_esperada;
} t_quantum_args;

static bool cpu_esta_libre(void* ptr){
    t_cpu* cpu = ptr;
    return cpu->libre;
}

static t_cpu* obtener_cpu_libre(){
    t_cpu* cpu = NULL;

    pthread_mutex_lock(&mutex_cpus);

    cpu = list_find(lista_cpus, cpu_esta_libre);

    if(cpu != NULL){
        cpu->libre = false;
    }

    pthread_mutex_unlock(&mutex_cpus);

    return cpu;
}

static t_pcb* obtener_primero_de_cola_ready(t_list* cola){
    if(list_is_empty(cola)){
        return NULL;
    }
    t_pcb* pcb=list_get(cola,0);
    return pcb;
}

static t_pcb* seleccionar_fifo_en_cola(t_list* cola){
    usar_quantum = 0;
    return obtener_primero_de_cola_ready(cola);
}

static t_pcb* seleccionar_rr_en_cola(t_list* cola){
    usar_quantum = 1;
    return obtener_primero_de_cola_ready(cola);
}

static t_pcb* seleccionar_fifo(void){
    usar_quantum=0;

    t_pcb* pcb;
    pthread_mutex_lock(&mutex_ready);
    pcb = obtener_primero_de_cola_ready(estado_ready->procesos);
    pthread_mutex_unlock(&mutex_ready);
    return pcb;
}

static t_pcb* seleccionar_rr(void) {
    // RR reutiliza FIFO; el cambio real esta en el post-dispatch.
    usar_quantum = 1;
    //FIFO
    t_pcb* pcb;
    pthread_mutex_lock(&mutex_ready);
    pcb = obtener_primero_de_cola_ready(estado_ready->procesos);
    pthread_mutex_unlock(&mutex_ready);
    return pcb;
}

static t_pcb* seleccionar_multinivel(void) {
    t_pcb* pcb = NULL;

    pthread_mutex_lock(&mutex_ready);

    if (estado_ready->colas_prioridad != NULL) {
        for (int i = 0; i < list_size(estado_ready->colas_prioridad); i++) {
            t_cola_prioridad* cola_prioridad = list_get(estado_ready->colas_prioridad, i);

            if (cola_prioridad != NULL && !list_is_empty(cola_prioridad->procesos)) {
                if(cola_prioridad->algoritmoDeLaCola == FIFO){
                    pcb = seleccionar_fifo_en_cola(cola_prioridad->procesos);
                    break;
                }else{
                    pcb = seleccionar_rr_en_cola(cola_prioridad->procesos);
                    break;
                }
                break;
            }
        }
    }

    pthread_mutex_unlock(&mutex_ready);

    return pcb;
}

t_pcb* seleccionar_siguiente_proceso(void) {
    switch (algoritmo_actual) {
    case FIFO:
        return seleccionar_fifo();
    case RR:
        return seleccionar_rr();
    case MULTINIVEL:
        return seleccionar_multinivel();
    default:
        return seleccionar_fifo();
    }
}

// ================= ENVIO =================
void enviar_proceso_a_cpu(int cpu_socket, t_pcb* pcb) {
    t_paquete* paquete = crear_paquete(EJECUTAR_PROCESO);
    agregar_a_paquete(paquete, &pcb->pid, sizeof(int));
    enviar_paquete(paquete, cpu_socket);
    eliminar_paquete(paquete);

    log_info(logger, "## (%d) Enviado a CPU %d", pcb->pid, cpu_socket);
}

static void* temporizador_rr(void* arg) {
    t_quantum_args* data = arg;

    if (quantum > 0) {
        usleep(quantum * 1000);
    }

    if (data->cpu->pid_ejecutando == data->pid && data->cpu->rafaga_id == data->rafaga_id_esperada) {
        enviar_interrupcion(data->cpu, data->pid, INTERRUPCION_FIN_DE_QUANTUM);
    }

    free(data);
    return NULL;
}

void iniciar_quantum(t_cpu* cpu, int pid) {
    if (cpu == NULL || quantum <= 0) {
        return;
    }

    t_quantum_args* data = malloc(sizeof(t_quantum_args));
    if (data == NULL) {
        return;
    }

    data->cpu = cpu;
    data->pid = pid;
    data->rafaga_id_esperada = cpu->rafaga_id;

    pthread_t hilo_quantum;
    pthread_create(&hilo_quantum, NULL, temporizador_rr, data);
    pthread_detach(hilo_quantum);
}

void* planificador_corto_plazo(void* arg){
    (void)arg;

    while(1){

        sem_wait(&procesosEnReady);

        if(bsod_activado){
            break;
        }

        sem_wait(&cpus_libres);

        if(bsod_activado){
            break;
        }

        t_pcb* pcb = seleccionar_siguiente_proceso();

        if(pcb == NULL){
            sem_post(&cpus_libres);
            sem_post(&procesosEnReady);
            continue;
        }

        t_cpu* cpu = obtener_cpu_libre();

        if(cpu == NULL){
            sem_post(&cpus_libres);
            sem_post(&procesosEnReady);
            continue;
        }

        mover_ready_a_exec(pcb);

        cpu->pid_ejecutando = pcb->pid;
        cpu->rafaga_id++;

        enviar_proceso_a_cpu(cpu->socket,pcb);

        if(usar_quantum==1){
            iniciar_quantum(cpu, pcb->pid);
        }
    }

    return NULL;
}

void inicializarPlanificadorCortoPlazo() {
    pthread_t hiloPlanificador;
    pthread_create(&hiloPlanificador, NULL, planificador_corto_plazo, NULL);
    pthread_detach(hiloPlanificador);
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
    t_pcb* pcb = NULL;
    pthread_mutex_lock(&mutex_block);
    for(int i = 0; i < list_size(estado_block->procesos); i++){
        t_pcb* candidato = list_get(estado_block->procesos,i);
        
        if(candidato == NULL || candidato->tipo_de_io != tipo || candidato->estado_de_bloqueo != BLOCK_ESPERANDO_IO ){
            continue;
        }

        pcb = candidato;
        pcb->estado_de_bloqueo = BLOCK_EJECUTANDO_IO;
        break;
    }
    pthread_mutex_unlock(&mutex_block);
    return pcb;
}

void* gestionar_io(void* arg){
    
    tipo_io tipo = *((tipo_io*)arg);
    sem_t* sem_io = obtener_sem_io(tipo);
    pthread_mutex_t* mutex_io = obtener_mutex_io(tipo);
    t_list* lista_io = obtener_lista_io(tipo);

    while(1){
        if(bsod_activado){
            break;
        }
        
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
            t_paquete* memoria= crear_paquete(LECTURA_MEMORIA);
            agregar_a_paquete(memoria, &(pcb->pid), sizeof(int)); //[pid][direccion][cantidadBytes]
            agregar_a_paquete(memoria,&(pcb->registro_direccion_fisica), sizeof(uint32_t));
            agregar_a_paquete(memoria, &(pcb->cantidad_de_Bytes), sizeof(int));
            enviar_paquete(memoria, fd_cliente_kernel_Memory);
            
            eliminar_paquete(a_enviar);
            eliminar_paquete(memoria);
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

void finalizar_proceso(int pid) {
    
    t_pcb* pcb = NULL;

    for (int i = 0; i < list_size(estado_exec->procesos); i++) {
        t_pcb* actual = list_get(estado_exec->procesos, i);

        if (actual != NULL && actual->pid == pid) {
            pcb = actual;
            break;
        }
    }

    if (pcb == NULL) {
        log_warning(logger, "No se encontro el PCB en EXEC para el PID %d", pid);
        return;
    }
    
    mover_exec_a_exit(pcb);
}

void liberar_cpu(int socket_cpu) {
    bool cpu_encontrada = false;

    pthread_mutex_lock(&mutex_cpus);

    for (int i = 0; i < list_size(lista_cpus); i++) {
        t_cpu* cpu = list_get(lista_cpus, i);

        if (cpu != NULL && cpu->socket == socket_cpu) {
            cpu->libre = true;
            cpu->pid_ejecutando = -1;
            cpu_encontrada = true;
            break;
        }
    }

    pthread_mutex_unlock(&mutex_cpus);

    if (cpu_encontrada) {
        sem_post(&cpus_libres);
    }
}