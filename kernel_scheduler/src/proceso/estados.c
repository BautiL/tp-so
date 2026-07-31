#include "estados.h"
#include "conexion/conexion.h"
#include "conexion/manager_cpu.h"
#include "planificacion/kernel_mutex.h"

t_estado *estado_new = NULL;
t_estado *estado_ready = NULL;
t_estado *estado_exec = NULL;
t_estado *estado_block = NULL;
t_estado *estado_exit = NULL;
t_estado* estado_suspend_ready = NULL;
t_estado* estado_suspend_block = NULL;

pthread_mutex_t mutex_new = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_ready = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_exec = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_block = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_exit = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_suspend_ready = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_suspend_block = PTHREAD_MUTEX_INITIALIZER;

sem_t procesosBlockeadosPorIO_Sleep;
sem_t procesosBlockeadosPorIO_Stdin;
sem_t procesosBlockeadosPorIO_Stdout;
sem_t procesosBlockeadosPorMutex;
sem_t procesosEnReady;
sem_t procesosEnNew;
sem_t procesosEnSuspendReady;

int contador_global_tiempo_suspendido;

static t_estado* crear_estado(estado_proceso nombre) {
    t_estado* estado = malloc(sizeof(t_estado));
    if (estado == NULL) {
        return NULL;
    }

    estado->estado = nombre;
    estado->procesos = list_create();
    estado->colas_prioridad = NULL;

    if (estado->procesos == NULL) {
        free(estado);
        return NULL;
    }
    return estado;
}

void destruir_estado(t_estado *estado) {
    if (estado == NULL) {
        return;
    }

    if (estado->procesos != NULL) {
        list_destroy(estado->procesos);
    }

    free(estado);
}

static pthread_mutex_t* obtener_mutex_de_estado(estado_proceso estado){
    switch (estado)
    {
    case NEW:
        return &mutex_new;
    case READY:
        return &mutex_ready;
    case EXEC:
        return &mutex_exec;
    case BLOCK:
        return &mutex_block;
    case EEXIT:
        return &mutex_exit;
    case SUSP_READY:
        return &mutex_suspend_ready;
    case SUSP_BLOCK:
        return &mutex_suspend_block;
    default:
        return NULL; 
    }
}

static char* estado_a_string(estado_proceso estado){
    switch(estado){
        case NEW: return "NEW";
        case READY: return "READY";
        case EXEC: return "EXEC";
        case BLOCK: return "BLOCK";
        case SUSP_BLOCK: return "SUSP_BLOCK";
        case SUSP_READY: return "SUSP_READY";
        case EEXIT: return "EXIT";
        default: return "DESCONOCIDO";
    }
}

static t_cola_prioridad* obtener_cola_ready_por_prioridad(int prioridad){

    if(algoritmo_actual != MULTINIVEL){
        return NULL;
    }

    if(estado_ready->colas_prioridad == NULL){
        return NULL;
    }

    if(prioridad < 0 || prioridad >= cantidad_colas){
        return NULL;
    }

    return list_get(estado_ready->colas_prioridad,prioridad);
}


static void mover_proceso(t_pcb* proceso,t_estado* cola_origen,t_estado* cola_destino) {
    if (proceso == NULL || cola_origen == NULL || cola_destino == NULL){
        return;
    }
    pthread_mutex_lock(&(proceso->mutex_pcb));

    pthread_mutex_t* mutex_origen = obtener_mutex_de_estado(cola_origen->estado);
    pthread_mutex_t* mutex_destino = obtener_mutex_de_estado(cola_destino->estado);

    if (mutex_origen == NULL || mutex_destino == NULL) {
        pthread_mutex_unlock(&(proceso->mutex_pcb));   // <-- agregar esto
        return;
    }


    //Sacamos el proceso de la cola origen
    pthread_mutex_lock(mutex_origen);
    if (algoritmo_actual == MULTINIVEL && cola_origen->estado == READY){
        t_cola_prioridad* cola= obtener_cola_ready_por_prioridad(proceso->prioridad);
        if (cola== NULL)
        {
            log_error(logger, "prioridad invalida : %d", proceso->prioridad);
            abort();
        }
        
        list_remove_element(cola->procesos, proceso);
    }else{
        list_remove_element(cola_origen->procesos,proceso);
    }
    pthread_mutex_unlock(mutex_origen);

    
    //Actualizamos el estado del PCB
    proceso->estado = cola_destino->estado;
    

    //Agregamos el proceso a la cola destino
    pthread_mutex_lock(mutex_destino);
     if (algoritmo_actual == MULTINIVEL &&cola_destino->estado == READY) {
        t_cola_prioridad* cola =obtener_cola_ready_por_prioridad(proceso->prioridad);
         if (cola == NULL) {
            log_error(logger,"Prioridad invalida: %d",proceso->prioridad);
            abort();
        }
        list_add(cola->procesos,proceso);
     }else{
        list_add(cola_destino->procesos,proceso);
     }
    pthread_mutex_unlock(mutex_destino);
    pthread_mutex_unlock(&(proceso->mutex_pcb));
    log_info(logger, "## (%d) Pasa del estado %s al estado %s",proceso->pid, estado_a_string(cola_origen->estado), estado_a_string(cola_destino->estado));
}

void inicializar_colas_multinivel(){
    estado_ready->colas_prioridad=list_create();
    for(int i = 0; i<cantidad_colas; i++){
        t_cola_prioridad* cola = malloc(sizeof(t_cola_prioridad));

        cola->prioridadDeLaCola = i;
        cola->algoritmoDeLaCola = string_a_algoritmo(queues_algorithms[i]);
        cola->procesos = list_create();

        list_add(estado_ready->colas_prioridad, cola);
    }
}

void inicializar_Estados_y_Semaforos(void) {
    estado_new = crear_estado(NEW);
    estado_ready = crear_estado(READY);
    estado_exec = crear_estado(EXEC);
    estado_block = crear_estado(BLOCK);
    estado_exit = crear_estado(EEXIT);
    estado_suspend_ready = crear_estado(SUSP_READY);
    estado_suspend_block = crear_estado(SUSP_BLOCK);
    sem_init(&procesosBlockeadosPorIO_Sleep, 0, 0);
    sem_init(&procesosBlockeadosPorIO_Stdin, 0, 0);
    sem_init(&procesosBlockeadosPorIO_Stdout, 0, 0);
    sem_init(&procesosBlockeadosPorMutex, 0, 0);
    sem_init(&procesosEnReady,0, 0);
    sem_init(&procesosEnNew,0,0);
    sem_init(&procesosEnSuspendReady,0,0);

    if(algoritmo_actual == MULTINIVEL){
        inicializar_colas_multinivel();
    }
}

static t_pcb* obtener_proceso_menos_prioritario_en_exec(void){

    t_pcb* peor = NULL;

    int cantidad =list_size(estado_exec->procesos);

    for(int i = 0; i < cantidad; i++){
        t_pcb* actual =list_get(estado_exec->procesos,i);

        if(actual == NULL){
            continue;
        }

        if(peor == NULL){
            peor = actual;
            continue;
        }

        // numero mas grande = menos prioridad
        if(actual->prioridad > peor->prioridad){

            peor = actual;
        }
    }

    return peor;
}

static void verificar_desalojo_por_prioridad(t_pcb* nuevoEnReady){

    if(nuevoEnReady == NULL){
        return;
    }
    if(existe_cpu_libre()){
        return;
    }

    pthread_mutex_lock(&mutex_exec);

    t_pcb* peor = obtener_proceso_menos_prioritario_en_exec();

    int pid_a_desalojar = -1;

    if(peor != NULL && nuevoEnReady->prioridad < peor->prioridad){
        pid_a_desalojar = peor->pid;
    }

    pthread_mutex_unlock(&mutex_exec);

    if(pid_a_desalojar == -1){
        return;
    }

    t_cpu* cpu = buscar_cpu_por_pid(pid_a_desalojar);

    if (cpu != NULL)
    {
        log_info(logger, "## (%d) Prioridad: %d - Desalojado por cola más prioritaria por el proceso %d con prioridad %d",pid_a_desalojar, peor->prioridad, nuevoEnReady->pid, nuevoEnReady->prioridad);
        enviar_interrupcion(cpu, pid_a_desalojar, INTERRUPCION_DESALOJO_POR_PRIORIDAD);
    }

}

void agregar_a_new(t_pcb *proceso){
    proceso->estado = NEW;
    pthread_mutex_lock(&mutex_new);
    list_add(estado_new->procesos, proceso);
    pthread_mutex_unlock(&mutex_new);
    sem_post(&procesosEnNew);
    log_info(logger,"## (%d) Pasa al estado NEW", proceso->pid);
}

void mover_new_a_ready(t_pcb* proceso) {
    mover_proceso(proceso, estado_new, estado_ready);
    if (algoritmo_actual == MULTINIVEL && queue_preemption == true)
    {
        verificar_desalojo_por_prioridad(proceso);
    }
    
    sem_post(&procesosEnReady);
}

void mover_ready_a_exit(t_pcb* proceso) {
    liberar_mutexes_de_proceso(proceso);
    mover_proceso(proceso, estado_ready, estado_exit);
    sem_post(&sem_memoria_disponible);
}

void mover_ready_a_exec(t_pcb* proceso) {
    mover_proceso(proceso, estado_ready, estado_exec);
}

void mover_exec_a_ready(t_pcb* proceso) {
    mover_proceso(proceso, estado_exec, estado_ready);
    sem_post(&procesosEnReady);
}

typedef struct {
    t_pcb* pcb;
    int ciclo;
} t_args_temporizador;

static void* temporizador_suspension(void* arg)
{
    t_args_temporizador* args = (t_args_temporizador*)arg;
    
    // Copiamos a variables locales en la pila del hilo
    t_pcb* pcb = args->pcb;
    int mi_ciclo = args->ciclo;
    
    // Liberamos inmediatamente la memoria compartida
    free(args);

    usleep(timeout * 1000);

    bool suspender = false;

    pthread_mutex_lock(&(pcb->mutex_pcb));
    pthread_mutex_lock(&mutex_block);
    
    // Si sigue bloqueado en el mismo ciclo y no fue cancelado, se suspende
    // sin excepciones (SLEEP, MUTEX, STDIN o STDOUT). Con direcciones lógicas,
    // la traducción a física se resuelve en Kernel Memory recién en el momento
    // real del acceso, restaurando desde SWAP si hace falta.
    if(pcb->estado == BLOCK && !pcb->suspension_cancelada && pcb->ciclo_bloqueo == mi_ciclo)
    {
        pcb->estado = SUSP_BLOCK;
        pcb->tiempo_suspendido = __sync_fetch_and_add(&contador_global_tiempo_suspendido,1);
        suspender = true;
    }

    pthread_mutex_unlock(&mutex_block);
    pthread_mutex_unlock(&(pcb->mutex_pcb));
    
    if(suspender)
    {
        log_info(logger,"## (%d) Pasa del estado BLOCK al estado SUSP_BLOCK", pcb->pid);
        enviar_suspension_a_memoria(pcb->pid);
    }

    return NULL;
}


void iniciar_timer_suspension(t_pcb* pcb, int ciclo)
{
    if(pcb == NULL)
    {
        return;
    }

    t_args_temporizador* args = malloc(sizeof(t_args_temporizador));
    args->pcb = pcb;
    args->ciclo = ciclo;

    pthread_t hilo;
    pthread_create(&hilo,NULL,temporizador_suspension,args);
    pthread_detach(hilo);
}

void mover_exec_a_block(t_pcb* proceso) {
    pthread_mutex_lock(&(proceso->mutex_pcb));
    proceso->suspension_cancelada = false;
    proceso->ciclo_bloqueo++;
    int mi_ciclo = proceso->ciclo_bloqueo;
    tipo_io tipo = proceso->tipo_de_io;
    t_estado_block bloqueo = proceso->estado_de_bloqueo;
    pthread_mutex_unlock(&(proceso->mutex_pcb));
    mover_proceso(proceso, estado_exec, estado_block);

    iniciar_timer_suspension(proceso, mi_ciclo);

    // Postear el semáforo correcto según el motivo de bloqueo
    if (bloqueo == BLOCK_ESPERANDO_IO) {
        switch (tipo) {
            case IO_SLEEP:
                sem_post(&procesosBlockeadosPorIO_Sleep);
                break;
            case IO_STDIN:
                sem_post(&procesosBlockeadosPorIO_Stdin);
                break;
            case IO_STDOUT:
                sem_post(&procesosBlockeadosPorIO_Stdout);
                break;
            default:
                break;
        }
    } else {
        // Asumimos que si no es por IO, es por Mutex o similar
        sem_post(&procesosBlockeadosPorMutex);
    }
}

void mover_exec_a_exit(t_pcb* proceso) {
    liberar_mutexes_de_proceso(proceso);
    mover_proceso(proceso, estado_exec, estado_exit);
    sem_post(&sem_memoria_disponible);
}

void mover_block_a_ready(t_pcb* proceso) {
    mover_proceso(proceso, estado_block, estado_ready);
    if (algoritmo_actual == MULTINIVEL && queue_preemption == true)
    {
        verificar_desalojo_por_prioridad(proceso);
    }
    sem_post(&procesosEnReady);
}

void mover_block_a_exit(t_pcb* proceso) {
    liberar_mutexes_de_proceso(proceso);
    mover_proceso(proceso, estado_block, estado_exit);
    sem_post(&sem_memoria_disponible);
}

void mover_suspend_block_a_suspend_ready(t_pcb* proceso)
{

    pthread_mutex_lock(&mutex_block);
    list_remove_element(estado_block->procesos,proceso);
    pthread_mutex_unlock(&mutex_block);

    proceso->estado = SUSP_READY;

    pthread_mutex_lock(&mutex_suspend_ready);
    list_add(estado_suspend_ready->procesos,proceso);
    pthread_mutex_unlock(&mutex_suspend_ready);

    sem_post(&procesosEnSuspendReady);

    sem_post(&sem_memoria_disponible);

    log_info(logger,"## (%d) Pasa del estado SUSP_BLOCK al estado SUSP_READY",proceso->pid);
}

void mover_suspend_ready_a_ready(t_pcb* proceso)
{
    mover_proceso(proceso,estado_suspend_ready,estado_ready);

    if (algoritmo_actual == MULTINIVEL && queue_preemption == true)
    {
        verificar_desalojo_por_prioridad(proceso);
    }

    sem_post(&procesosEnReady);
}

void mover_de_exec_al_principio_de_la_cola_ready(t_pcb* pcb){
    pthread_mutex_lock(&mutex_exec);
    list_remove_element(estado_exec->procesos, pcb);
    pthread_mutex_unlock(&mutex_exec);

    pcb->estado = READY;

    pthread_mutex_lock(&mutex_ready);
    
    if (algoritmo_actual == MULTINIVEL) {
        t_cola_prioridad* cola = obtener_cola_ready_por_prioridad(pcb->prioridad);
         if (cola == NULL) {
            log_error(logger,"Prioridad invalida: %d",pcb->prioridad);
            abort();
        }
        list_add_in_index(cola->procesos,0,pcb);
     }else{
        list_add_in_index(estado_ready->procesos,0,pcb);
     }
    pthread_mutex_unlock(&mutex_ready);
    sem_post(&procesosEnReady);
    log_info(logger, "## (%d) Pasa del estado %s al estado %s",pcb->pid, estado_a_string(EXEC), estado_a_string(READY));
}

//==================Mover toda la lista a exit (PARA BSOD)====================================
void mover_a_exit_desde_estado(t_pcb* pcb, estado_proceso estado_origen)
{
    pcb->estado = EEXIT;
    pthread_mutex_lock(&mutex_exit);
    list_add(estado_exit->procesos,pcb);
    pthread_mutex_unlock(&mutex_exit);

    log_info(logger,"## (%d) Pasa del estado %s al estado EXIT",pcb->pid,estado_a_string(estado_origen));
}

void mover_todos_a_exit(t_estado* estado){
    pthread_mutex_t* mutex = obtener_mutex_de_estado(estado->estado);

    pthread_mutex_lock(mutex);

    if(estado->estado == READY && algoritmo_actual == MULTINIVEL)
    {
        for(int i = 0; i < list_size(estado->colas_prioridad); i++){
            t_cola_prioridad* cola =list_get(estado->colas_prioridad, i);

            while(!list_is_empty(cola->procesos)){
                t_pcb* pcb =list_remove(cola->procesos,0);
                mover_a_exit_desde_estado(pcb,estado->estado);
            }
        }
    }
    else
    {
        while(!list_is_empty(estado->procesos)){
            t_pcb* pcb = list_remove(estado->procesos,0);
            mover_a_exit_desde_estado(pcb,estado->estado);
        }
    }
    pthread_mutex_unlock(mutex);
}

//HELPERS

t_pcb* buscar_pcb_por_pid(int pid, t_estado* estado){
    pthread_mutex_t* mutex = obtener_mutex_de_estado(estado->estado);
    t_pcb* pcb = NULL;

    if (mutex != NULL) pthread_mutex_lock(mutex);

    for(int i = 0; i < list_size(estado->procesos); i++){
        t_pcb* actual = list_get(estado->procesos, i);
        if(actual != NULL && actual->pid == pid){
            pcb = actual;
            break;
        }
    }

    if (mutex != NULL) pthread_mutex_unlock(mutex);
    return pcb;
}

t_pcb* buscar_pcb_ready_por_pid(int pid){
    return buscar_pcb_por_pid(pid,estado_ready);
}

t_pcb* buscar_pcb_block_por_pid(int pid){
    return buscar_pcb_por_pid(pid, estado_block);
}

t_pcb* buscar_pcb_exec_por_pid(int pid){
    return buscar_pcb_por_pid(pid, estado_exec);
}