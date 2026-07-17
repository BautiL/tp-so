#include "manager_cpu.h"
#include "globals.h"
#include "conexion.h"          // enviar_proceso_a_cpu, intentar_compactar
#include "proceso/estados.h"   // mover_exec_a_ready

t_list* lista_cpus = NULL;
pthread_mutex_t mutex_cpus = PTHREAD_MUTEX_INITIALIZER;
sem_t cpus_libres;

pthread_mutex_t mutex_cantidad_total_cpus = PTHREAD_MUTEX_INITIALIZER;
int cantidad_total_cpus = 0;

void inicializar_cpu(){
    lista_cpus = list_create();
    sem_init(&cpus_libres, 0, 0);
}

t_cpu* buscar_cpu_por_pid(int pid){

    pthread_mutex_lock(&mutex_cpus);
    for(int i = 0; i < list_size(lista_cpus); i++){

        t_cpu* cpu = list_get(lista_cpus,i);

        if(cpu != NULL && cpu->pid_ejecutando == pid){
            pthread_mutex_unlock(&mutex_cpus);
            return cpu;
        }
    }
    pthread_mutex_unlock(&mutex_cpus);
    return NULL;
}

bool existe_cpu_libre(){

    bool libre = false;
    pthread_mutex_lock(&mutex_cpus);
    for(int i = 0; i < list_size(lista_cpus); i++){
        t_cpu* cpu = list_get(lista_cpus,i);
        if(cpu != NULL && cpu->libre){
            libre = true;
            break;
        }
    }
    pthread_mutex_unlock(&mutex_cpus);
    return libre;
}

void enviar_interrupcion(t_cpu* cpu, int pid,op_code code) {
    t_paquete* paquete = crear_paquete(code);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    enviar_paquete(paquete, cpu->socket);
    eliminar_paquete(paquete);
}

void eliminar_cpu(t_cpu* cpu){
    pthread_mutex_lock(&mutex_cpus);
    bool removida = list_remove_element(lista_cpus,cpu);
    pthread_mutex_unlock(&mutex_cpus);

    pthread_mutex_lock(&mutex_cantidad_total_cpus);
    cantidad_total_cpus--;
    pthread_mutex_unlock(&mutex_cantidad_total_cpus);

    if(removida){
        close(cpu->socket);
        free(cpu);
    }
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

bool cpu_esta_libre(void* ptr){
    t_cpu* cpu = ptr;
    return cpu->libre && !cpu->esperando_syscall_no_bloqueante;
}

bool todas_cpus_libres() {
    bool todas_libres = true;
    
    pthread_mutex_lock(&mutex_cpus);
    for(int i = 0; i < list_size(lista_cpus); i++) {
        t_cpu* cpu = list_get(lista_cpus, i);
        // Si hay al menos una ocupada, fallamos la verificación
        if(cpu != NULL && !cpu->libre) { 
            todas_libres = false;
            break;
        }
    }
    pthread_mutex_unlock(&mutex_cpus);
    
    return todas_libres;
}

void frenar_y_desalojar_cpus() {
    log_info(logger, "Iniciando freno de CPUs para compactación...");

    // 1. Levantamos la barrera: ¡El Dispatcher no puede enviar nuevos procesos!
    compactacion_activada = true;

    // 2. Le disparamos una interrupción a cada CPU que esté trabajando
    pthread_mutex_lock(&mutex_cpus);
    for(int i = 0; i < list_size(lista_cpus); i++) {
        t_cpu* cpu = list_get(lista_cpus, i);
        
        if(cpu != NULL && !cpu->libre) {
            // OJO: Usá el op_code que tengas definido en utils.h para desalojos
            enviar_interrupcion(cpu, cpu->pid_ejecutando, DESALOJO_POR_COMPACTACION); 
            log_info(logger, "Interrupción enviada a CPU %d (PID %d)", cpu->socket, cpu->pid_ejecutando);
        }
    }
    pthread_mutex_unlock(&mutex_cpus);

    // 3. Nos quedamos esperando a que los hilos que atienden a las CPUs hagan su trabajo
    // (Reciban los contextos devueltos y llamen a liberar_cpu())
    while(!todas_cpus_libres()) {
        // Dormimos el hilo 50 milisegundos para no saturar el uso de la CPU real
        usleep(50000); 
    }

    log_info(logger, "Todas las CPUs fueron desalojadas exitosamente. Vía libre para compactar.");
}

t_cpu* obtener_cpu_libre(){
    t_cpu* cpu = NULL;

    pthread_mutex_lock(&mutex_cpus);

    cpu = list_find(lista_cpus, cpu_esta_libre);

    if(cpu != NULL && !cpu->esperando_syscall_no_bloqueante){
        cpu->libre = false;
    }

    pthread_mutex_unlock(&mutex_cpus);

    return cpu;
}

t_cpu* buscar_cpu_por_socket(int socket_cpu){
    pthread_mutex_lock(&mutex_cpus);
    for(int i= 0 ; i < list_size(lista_cpus); i++){
        t_cpu* cpu = list_get(lista_cpus, i);

        if (cpu != NULL && cpu->socket == socket_cpu)
        {
            pthread_mutex_unlock(&mutex_cpus);
            return cpu;
        }
    }
    pthread_mutex_unlock(&mutex_cpus);
    return NULL;
}

t_cpu* buscar_cpu_reservada_para_pid(int pid){
    pthread_mutex_lock(&mutex_cpus);
    for(int i = 0; i < list_size(lista_cpus); i++){
        t_cpu* cpu = list_get(lista_cpus, i);
        if(cpu != NULL && cpu->esperando_syscall_no_bloqueante
           && cpu->pid_de_la_syscall_no_bloqueante == pid){
            pthread_mutex_unlock(&mutex_cpus);
            return cpu;
        }
    }
    pthread_mutex_unlock(&mutex_cpus);
    return NULL;
}

// Se usa para MEM_ALLOC y para MUTEX_LOCK cuando queda bloqueado:
// syscalls cuya resolución puede demorar un tiempo indeterminado
// (depende de la compactación o de otro proceso). No cuentan para
// syscalls_no_bloqueantes_en_curso porque esperarlas generaría deadlock.
void reservar_cpu_para_syscall_larga(t_cpu* cpu, int pid){
    if (cpu == NULL) return;

    pthread_mutex_lock(&mutex_cpus);
    cpu->esperando_syscall_no_bloqueante = true;
    cpu->pid_de_la_syscall_no_bloqueante = pid;
    pthread_mutex_unlock(&mutex_cpus);

    liberar_cpu(cpu->socket); // libre=true, pid_ejecutando=-1, sem_post(cpus_libres)

    // Por si esta era la última CPU que faltaba para confirmar
    if (compactacion_activada){
        intentar_compactar();
    }
}

// Se usa cuando la syscall larga finalmente se resuelve (CREACION_OK,
// o el mutex se desbloqueó) y compactacion_activada es false, o sea,
// se puede retomar en la misma CPU que quedó reservada.
void reanudar_en_cpu_reservada(t_cpu* cpu, t_pcb* pcb){
    pthread_mutex_lock(&mutex_cpus);
    cpu->esperando_syscall_no_bloqueante = false;
    cpu->pid_de_la_syscall_no_bloqueante = -1;
    bool estaba_libre = cpu->libre;
    if (estaba_libre){
        cpu->libre = false;
        cpu->pid_ejecutando = pcb->pid;
    }
    pthread_mutex_unlock(&mutex_cpus);

    if (estaba_libre){
        // Compensamos el sem_post que hizo liberar_cpu() al reservarla,
        // porque la estamos retomando "a mano" sin pasar por obtener_cpu_libre().
        sem_wait(&cpus_libres);
        enviar_proceso_a_cpu(cpu->socket, pcb);
    } else {
        // No debería pasar si el flag se respeta bien en obtener_cpu_libre(),
        // pero por las dudas no la pisamos: el proceso va a READY.
        mover_exec_a_ready(pcb);
    }
}