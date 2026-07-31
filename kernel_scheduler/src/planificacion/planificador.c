#include "planificador.h"
#include "./globals.h"
#include "conexion/conexion.h"
#include "proceso/estados.h"
#include "conexion/manager_cpu.h"
#include "planificacion/kernel_mutex.h"

int pid_counter = 0;
pthread_mutex_t mutex_pid_counter = PTHREAD_MUTEX_INITIALIZER;
int usar_quantum = 0;

bool desuspension_en_curso = false;
pthread_mutex_t mutex_desuspension = PTHREAD_MUTEX_INITIALIZER;
int pid_en_desuspension = -1; 

void inicializar_creacion_de_proceso(int pid, int prioridad, char* path){
    log_info(logger, "Inicializando creación de proceso: PID=%d, Prioridad=%d, Path=%s", pid, prioridad, path);
    if(algoritmo_actual == MULTINIVEL){
        if(prioridad < 0 || prioridad >= cantidad_colas){
            log_error(logger,"Prioridad invalida %d. Prioridad Maxima: %d",prioridad,(cantidad_colas-1));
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
    pcb->ciclo_bloqueo = 0;
    pcb->estado = NEW;
    pcb->suspension_cancelada = false;
    pcb->esperando_memoria = false;
    pthread_mutex_init(&(pcb->mutex_pcb), NULL);
    return pcb;
}

void crear_proceso_inicial(char* path) {
    int pid_inicial = pid_counter;
    pid_counter++; 
    
    inicializar_creacion_de_proceso(pid_inicial, 0, path);
}

//=================PLANIFICADOR LARGO PLAZO=========================
void* planificador_largo_plazo(void* arg){
    (void)arg;
    while(1){
        sem_wait(&procesosEnNew);
        pthread_mutex_lock(&mutex_bsod);
        if (bsod_activado)
        {
            pthread_mutex_unlock(&mutex_bsod);
            break;
        }
        pthread_mutex_unlock(&mutex_bsod);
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
    mover_todos_a_exit(estado_suspend_block);

    exit(EXIT_FAILURE);
}

void inicializarPlanificadorLargoPlazo() {
    pthread_t hiloPlanificador;
    pthread_create(&hiloPlanificador, NULL, planificador_largo_plazo, NULL);
    pthread_detach(hiloPlanificador);
}

//==============Planificador mediano plazo===============

static bool comparar_suspendidos_por_prioridad_y_por_tiempo(void* a, void* b){
    t_pcb* pcbA = (t_pcb*) a;
    t_pcb* pcbB = (t_pcb*) b;
    
    if (pcbA->prioridad != pcbB->prioridad)
    {
        return pcbA->prioridad < pcbB->prioridad;
    }

    return pcbA->tiempo_suspendido < pcbB->tiempo_suspendido;
}

void intentar_desuspender(){
    pthread_mutex_lock(&mutex_suspend_ready);
    list_sort(estado_suspend_ready->procesos, comparar_suspendidos_por_prioridad_y_por_tiempo);

    t_pcb* candidato = NULL;
    pthread_mutex_lock(&mutex_pids_fallidos);
    for (int i = 0; i < list_size(estado_suspend_ready->procesos) && candidato == NULL; i++) {
        t_pcb* pcb = list_get(estado_suspend_ready->procesos, i);
        bool ya_fallo = false;
        for (int j = 0; j < list_size(pids_fallidos_esta_ronda); j++) {
            if (*(int*)list_get(pids_fallidos_esta_ronda, j) == pcb->pid) { ya_fallo = true; break; }
        }
        if (!ya_fallo) candidato = pcb;
    }
    pthread_mutex_unlock(&mutex_pids_fallidos);
    pthread_mutex_unlock(&mutex_suspend_ready);

    if (candidato == NULL) return; // nadie de los suspendidos entra en esta ronda

    pthread_mutex_lock(&mutex_desuspension);
    if (desuspension_en_curso) { pthread_mutex_unlock(&mutex_desuspension); return; }
    desuspension_en_curso = true;
    pid_en_desuspension = candidato->pid;
    pthread_mutex_unlock(&mutex_desuspension);

    t_paquete* a_enviar = crear_paquete(DES_SUSPENDER_PROCESO);
    agregar_a_paquete(a_enviar, &(candidato->pid), sizeof(int));
    enviar_paquete(a_enviar, fd_cliente_kernel_Memory);
    eliminar_paquete(a_enviar);
}

void* planificador_mediano_plazo(void* arg) {
    (void)arg;

    while (1) {
        // Esperar que haya memoria disponible
        sem_wait(&sem_memoria_disponible);
        pthread_mutex_lock(&mutex_bsod);
        if (bsod_activado){ 
            pthread_mutex_unlock(&mutex_bsod);
            break;
        }
        pthread_mutex_unlock(&mutex_bsod);

        // Verificar si hay algo que desuspender antes de intentar
        pthread_mutex_lock(&mutex_suspend_ready);
        bool hay_suspendidos = !list_is_empty(estado_suspend_ready->procesos);
        pthread_mutex_unlock(&mutex_suspend_ready);

        if (!hay_suspendidos) {
            // No hay nadie suspendido, ignorar este evento de memoria
            continue;
        }
        
        pthread_mutex_lock(&mutex_desuspension);

        if(desuspension_en_curso){
            pthread_mutex_unlock(&mutex_desuspension);
            continue;
        }

        pthread_mutex_unlock(&mutex_desuspension);

        pthread_mutex_lock(&mutex_pids_fallidos);
        list_clean_and_destroy_elements(pids_fallidos_esta_ronda, free);
        pthread_mutex_unlock(&mutex_pids_fallidos);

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

static void* temporizador_rr(void* arg) {
    t_quantum_args* arg_ptr = (t_quantum_args*) arg;
    
    // Copiamos a variables locales
    t_cpu* mi_cpu = arg_ptr->cpu;
    int mi_pid = arg_ptr->pid;
    int mi_rafaga = arg_ptr->rafaga_id_esperada;
    
    // Liberamos la memoria del montón (heap) inmediatamente
    free(arg_ptr); 

    if (quantum > 0) {
        usleep(quantum * 1000);
    }

    pthread_mutex_lock(&mutex_cpus);
    // Usamos las variables locales
    bool sigue_vigente = (mi_cpu->pid_ejecutando == mi_pid && 
                          mi_cpu->rafaga_id == mi_rafaga);
    pthread_mutex_unlock(&mutex_cpus);

    if (sigue_vigente) {
        enviar_interrupcion(mi_cpu, mi_pid, INTERRUPCION_FIN_DE_QUANTUM);
    }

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
        pthread_mutex_lock(&mutex_compactacion);
        if (compactacion_activada)
        {
            pthread_mutex_unlock(&mutex_compactacion);
            sem_wait(&sem_fin_compactacion);
            continue;
        }
        pthread_mutex_unlock(&mutex_compactacion);

        sem_wait(&procesosEnReady);

        pthread_mutex_lock(&mutex_bsod);
        if(bsod_activado){
            pthread_mutex_unlock(&mutex_bsod);
            break;
        }
        pthread_mutex_unlock(&mutex_bsod);

        sem_wait(&cpus_libres);
        pthread_mutex_lock(&mutex_bsod);
        if(bsod_activado){
            pthread_mutex_unlock(&mutex_bsod);
            break;
        }
        pthread_mutex_unlock(&mutex_bsod);

        t_pcb* pcb = seleccionar_siguiente_proceso();

        if(pcb == NULL){
            sem_post(&cpus_libres);
            sem_post(&procesosEnReady);
            usleep(1000);
            continue;
        }

        if (pcb->esperando_memoria)
        {
            sem_post(&cpus_libres);
            sem_post(&procesosEnReady);
            usleep(1000); // pequeña pausa para no spinear
            continue;
        }
        

        t_cpu* cpu = obtener_cpu_libre();

        if(cpu == NULL){
            sem_post(&cpus_libres);
            sem_post(&procesosEnReady);
            usleep(1000);
            continue;
        }

        mover_ready_a_exec(pcb);

        pthread_mutex_lock(&mutex_cpus);
        cpu->pid_ejecutando = pcb->pid;
        cpu->rafaga_id++;
        pthread_mutex_unlock(&mutex_cpus);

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