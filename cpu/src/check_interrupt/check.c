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
        log_warning(logger, "## Interrupción recibida: %d", operacion);

        t_motivo_interrupcion motivo_mapeado;

        switch (operacion) {
            case INTERRUPCION_FIN_DE_QUANTUM:
                motivo_mapeado = INT_QUANTUM;
                break;
            case INTERRUPCION_DESALOJO_POR_PRIORIDAD:
                motivo_mapeado = INT_DESALOJO_POR_PRIORIDAD;
                break;
            case INTERRUPCION_DESALOJO_POR_COMPACTACION:
                motivo_mapeado = INT_DESALOJO_POR_COMPACTACION;
                break;
            default:
                log_warning(logger, "Operación desconocida: %d", operacion);
                continue;
        }

        t_buffer* buffer = recibir_buffer(fd_kernel_scheduler);
        uint32_t pid_recibido = extraer_uint32_del_buffer(buffer);
        eliminar_buffer(buffer);

        pthread_mutex_lock(&mutex_interrupcion);
        hay_interrupcion = true;
        pid_a_interrumpir = pid_recibido;
        motivo_actual = motivo_mapeado;
        pthread_mutex_unlock(&mutex_interrupcion);

        log_warning(logger, "Interrupción para PID %d, motivo: %d", pid_recibido, motivo_mapeado);
    }
    return NULL;
}

void devolver_interrupcion_al_kernel(uint32_t pid, t_motivo_interrupcion motivo, int socket_kernel) {
   t_paquete* paquete = crear_paquete(PROCESO_DESALOJADO);

    // Mapeamos el motivo de interrupción al motivo de desalojo que Kernel entiende
    t_motivo_desalojo motivo_desalojo;
    switch (motivo) {
        case INT_QUANTUM:
            motivo_desalojo = DESALOJO_POR_FIN_DE_QUANTUM;
            break;
        case INT_DESALOJO_POR_PRIORIDAD:
            motivo_desalojo = DESALOJO_POR_PRIORIDAD;
            break;
        case INT_DESALOJO_POR_COMPACTACION:
            motivo_desalojo = DESALOJO_POR_COMPACTACION;
            break;
        default:
            motivo_desalojo = DESALOJO_POR_FIN_DE_QUANTUM;
            break;
    }

    // Kernel extrae primero motivo, después pid (ese es el orden en handle_proceso_desalojado)
    agregar_a_paquete(paquete, &motivo_desalojo, sizeof(t_motivo_desalojo));
    agregar_a_paquete(paquete, &pid, sizeof(int)); // int, no uint32_t, para que coincida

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