#include "check.h"
#include "utils/utils.h"
#include "cpu.h"

bool hay_interrupcion = false;
uint32_t pid_a_interrumpir = 0;
t_motivo_interrupcion motivo_actual = SIN_INTERRUPCION;

// Mutex para proteger el buzón (opcional pero muy recomendado)
pthread_mutex_t mutex_interrupcion = PTHREAD_MUTEX_INITIALIZER;

void* manejar_interrupt(void* arg) {
    while (1) {
        op_code operacion = recibir_operacion(fd_kernel_scheduler);
        log_warning(logger, "## Interrupción recibida");

        if (operacion == INTERRUPCION_FIN_DE_QUANTUM) {
            t_buffer* buffer = recibir_buffer(fd_kernel_scheduler);
            uint32_t pid_recibido = extraer_uint32_del_buffer(buffer);
            eliminar_buffer(buffer);
            
            // Guardamos la interrupción de forma segura
            pthread_mutex_lock(&mutex_interrupcion);
            hay_interrupcion = true;
            pid_a_interrumpir = pid_recibido;
            motivo_actual = INT_QUANTUM;
            pthread_mutex_unlock(&mutex_interrupcion);
            
            log_warning(logger, "Llegó interrupción de Quantum para PID: %d", pid_recibido);
        }
    }
    return NULL;
}

void devolver_interrupcion_al_kernel(uint32_t pid, t_motivo_interrupcion motivo, int socket_kernel) {
    // 1. Usamos el motivo (ej: FIN_DE_QUANTUM) como código de operación de red
    t_paquete* paquete = crear_paquete(motivo); 

    // 2. Como el Kernel ya tiene el PCB gigante guardado de su lado, 
    // solo hace falta mandarle el número de PID para que sepa cuál es.
    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));

    // 3. Enviamos y limpiamos
    enviar_paquete(paquete, socket_kernel);
    eliminar_paquete(paquete);

    log_info(logger, "Control devuelto al Kernel. PID: %d, Motivo: %d", pid, motivo);
}

bool check_interrupt() {
    bool desalojar = false;

    pthread_mutex_lock(&mutex_interrupcion);
    
    if (hay_interrupcion) {
        // Chequeamos si la interrupción es para el proceso que estamos corriendo AHORA
        if (pid_a_interrumpir == pcb_actual->pid) {
            
            log_info(logger, "Atendiendo interrupción. Desalojando PID: %d", pcb_actual->pid);
            
            // 1. Actualizar contexto en Memoria (Como pide tu enunciado)
            // Esto implica mandar los registros (AX, BX, PC, etc.) por socket a Kernel Memory
            actualizar_contexto_en_memoria(pcb_actual, fd_kernel_memory);
            
            // 2. Devolver PID y motivo al Kernel Scheduler
            devolver_interrupcion_al_kernel(pcb_actual->pid, motivo_actual, fd_kernel_scheduler);
            
            desalojar = true; // Le avisamos al ciclo que corte
            
        } else {
            // CASO CONTRARIO: Se descarta la interrupción
            log_info(logger, "Interrupción descartada. Era para PID %d pero ejecuta PID %d", 
                     pid_a_interrumpir, pcb_actual->pid);
        }
        
        // Vaciamos el buzón (ya la atendimos o la descartamos)
        hay_interrupcion = false;
        motivo_actual = SIN_INTERRUPCION;
    }
    
    pthread_mutex_unlock(&mutex_interrupcion);
    
    return desalojar;
}