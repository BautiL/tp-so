#include "planificador.h"
#include "./globals.h"
#include "conexion/conexion.h"
#include "proceso/estados.h"
#include "conexion/manager_cpu.h"
#include "planificacion/kernel_mutex.h"

int pid_counter = 0;
int usar_quantum = 0;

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
    pcb->suspension_cancelada = false;
    return pcb;
}

void crear_proceso_inicial(char* path) {
    int pid_inicial = pid_counter;
    pid_counter++; 
    
    // Le pasamos el PID dinámico (que la primera vez valdrá 0)
    inicializar_creacion_de_proceso(pid_inicial, 0, path);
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

static bool comparar_suspendidos_por_prioridad_y_por_tiempo(void* a, void* b){
    t_pcb* pcbA = (t_pcb*) a;
    t_pcb* pcbB = (t_pcb*) b;
    
    if (pcbA->prioridad != pcbB->prioridad)
    {
        return pcbA->prioridad < pcbB->prioridad;
    }

    return pcbA->tiempo_suspendido < pcbB->tiempo_suspendido;
}

static void intentar_desuspender() {
    pthread_mutex_lock(&mutex_suspend_ready);
    list_sort(estado_suspend_ready->procesos, comparar_suspendidos_por_prioridad_y_por_tiempo);
    t_pcb* pcbAdesuspender = list_get(estado_suspend_ready->procesos, 0);
    pthread_mutex_unlock(&mutex_suspend_ready);

    // 1. Mandamos la orden a Memoria
    t_paquete* a_enviar = crear_paquete(DES_SUSPENDER_PROCESO);
    agregar_a_paquete(a_enviar, &(pcbAdesuspender->pid), sizeof(uint32_t));
    enviar_paquete(a_enviar, fd_cliente_kernel_Memory);
    eliminar_paquete(a_enviar);

    // 2. Esperamos síncronamente la respuesta
    op_code respuesta_memoria;
    recv(fd_cliente_kernel_Memory, &respuesta_memoria, sizeof(op_code), MSG_WAITALL);

    // 3. Manejo del caso especial: COMPACTACIÓN
    if (respuesta_memoria == COMPACTACION) {
        log_info(logger, "Memoria requiere compactación. Frenando el sistema...");
        
        // A. El enunciado exige que las CPUs no ejecuten mientras se compacta
        // Acá deberías llamar a la función que mande interrupciones a tus CPUs 
        // y espere a que te devuelvan los contextos.
        frenar_y_desalojar_cpus(); 

        // B. Le avisamos a Memoria que las CPUs ya están libres y puede mover los datos
        op_code ok_comp = LISTO_PARA_COMPACTAR;
        send(fd_cliente_kernel_Memory, &ok_comp, sizeof(op_code), 0);

        // C. Esperamos a que Memoria termine de mover todos los bytes reales
        op_code fin_comp;
        recv(fd_cliente_kernel_Memory, &fin_comp, sizeof(op_code), MSG_WAITALL);
        log_info(logger, "Compactación finalizada. Retomando des-suspensión...");

        // D. Memoria reintenta asignar el hueco internamente, esperamos su veredicto final
        recv(fd_cliente_kernel_Memory, &respuesta_memoria, sizeof(op_code), MSG_WAITALL);
    }

    // 4. Resolvemos el destino del PCB
    if (respuesta_memoria == DESUSPENSION_OK) {
        
        log_info(logger, "PID: %d des-suspendido con éxito. Pasa a READY.", pcbAdesuspender->pid);
        
        // Usamos tu función directamente. Ella se encarga de sacarlo de 
        // SUSPEND_READY, meterlo a READY, verificar prioridades y postear el semáforo.
        mover_suspend_ready_a_ready(pcbAdesuspender); 
        
    } 
    else if (respuesta_memoria == DESUSPENSION_NO) {
        
        log_error(logger, "PID: %d no se pudo des-suspender (Out Of Memory). Pasa a EXIT.", pcbAdesuspender->pid);
        
        // 1. Lo sacamos de la cola de suspendidos manualmente
        pthread_mutex_lock(&mutex_suspend_ready);
        list_remove_element(estado_suspend_ready->procesos, pcbAdesuspender);
        pthread_mutex_unlock(&mutex_suspend_ready);

        // 2. Liberamos sus recursos bloqueantes (viendo que lo hacés en las demás transiciones a EXIT)
        liberar_mutexes_de_proceso(pcbAdesuspender);
        
        // 3. Usamos tu función comodín para mandarlo a la lista de EXIT
        mover_a_exit_desde_estado(pcbAdesuspender, SUSP_READY);
        
        // Opcional: Si tenés un semáforo para avisarle al hilo de finalización que hay 
        // un nuevo proceso en EXIT, acordate de postearlo acá.
    }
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
        
        if (compactacion_activada)
        {
            sem_wait(&sem_fin_compactacion);
            continue;
        }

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