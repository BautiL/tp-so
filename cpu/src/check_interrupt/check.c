#include "check.h"

bool hay_interrupcion = false;
uint32_t pid_a_interrumpir = 0;
t_motivo_interrupcion motivo_actual = SIN_INTERRUPCION;

// Mutex para proteger el buzón (opcional pero muy recomendado)
pthread_mutex_t mutex_interrupcion = PTHREAD_MUTEX_INITIALIZER;

void* manejar_interrupt(void* arg) {
    while (1) {
        op_code operacion = recibir_operacion(socket_cliente_interrupt);
        
        if (operacion == INTERRUPCION_QUANTUM) {
            t_buffer* buffer = recibir_buffer(socket_cliente_interrupt);
            uint32_t pid_recibido = extraer_uint32_del_buffer(buffer);
            destruir_buffer(buffer);
            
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

bool check_interrupt() {
    bool desalojar = false;

    pthread_mutex_lock(&mutex_interrupcion);
    
    if (hay_interrupcion) {
        // Chequeamos si la interrupción es para el proceso que estamos corriendo AHORA
        if (pid_a_interrumpir == pcb_actual->pid) {
            
            log_info(logger, "Atendiendo interrupción. Desalojando PID: %d", pcb_actual->pid);
            
            // 1. Actualizar contexto en Memoria (Como pide tu enunciado)
            // Esto implica mandar los registros (AX, BX, PC, etc.) por socket a Kernel Memory
            actualizar_contexto_en_memoria(pcb_actual, socket_memoria);
            
            // 2. Devolver PID y motivo al Kernel Scheduler
            devolver_interrupcion_al_kernel(pcb_actual->pid, motivo_actual, socket_cliente_dispatch);
            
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