#include "planificador.h"
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>

// ================= VARIABLES GLOBALES =================

t_list* cola_ready;
t_list* lista_cpus;

t_log* logger_global;

int pid_counter = 1;

// ================= INIT =================

void inicializar_planificador(t_log* logger) {
    cola_ready = list_create();
    lista_cpus = list_create();
    logger_global = logger;
}

// ================= PROCESO =================

t_pcb* crear_pcb(int pid, int prioridad) {
    t_pcb* pcb = malloc(sizeof(t_pcb));
    pcb->pid = pid;
    pcb->prioridad = prioridad;
    pcb->prioridad_original = prioridad;
    pcb->estado = NEW;
    return pcb;
}

void pasar_a_ready(t_pcb* pcb) {
    pcb->estado = READY;
    list_add(cola_ready, pcb);

    log_info(logger_global, "## (%d) Pasa del estado NEW al estado READY", pcb->pid);
}

void crear_proceso_inicial(char* path) {
    t_pcb* pcb = crear_pcb(0, 0);

    log_info(logger_global, "## (0) Se crea el proceso - Estado: NEW");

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

    log_info(logger_global, "## (%d) Enviado a CPU %d", pcb->pid, cpu_socket);
}

// ================= PLANIFICADOR =================

void* planificador_fifo(void* arg) {

    while(1) {

        if(!list_is_empty(cola_ready) && !list_is_empty(lista_cpus)) {

            t_pcb* pcb = list_remove(cola_ready, 0);
            int cpu_socket = (int)(long) list_get(lista_cpus, 0);

            pcb->estado = EXEC;

            log_info(logger_global, "## (%d) Pasa del estado READY al estado EXEC", pcb->pid);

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

void finalizar_proceso(int pid) {

    printf("Finalizando proceso %d\n", pid);

}

void liberar_cpu(int socket_cpu) {

    printf("Liberando CPU %d\n", socket_cpu);

}