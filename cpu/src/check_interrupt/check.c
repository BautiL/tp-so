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

        if (operacion == FIN_DE_QUANTUM) {
            t_buffer* buffer = recibir_buffer(fd_kernel_scheduler);
            uint32_t pid_recibido = extraer_uint32_del_buffer(buffer);
            eliminar_buffer(buffer);
            
            // Guardamos la interrupción de forma segura
            pthread_mutex_lock(&mutex_interrupcion);
            hay_interrupcion = true;
            pid_a_interrumpir = pid_recibido;
            motivo_actual = FIN_DE_QUANTUM;
            pthread_mutex_unlock(&mutex_interrupcion);
            
            log_warning(logger, "Llegó interrupción de Quantum para PID: %d", pid_recibido);
        }
    }
    return NULL;
}

void actualizar_contexto_en_memoria(t_pcb* pcb, int socket_memoria) {
    log_info(logger, "Enviando contexto actualizado a Memoria para el PID: %d", pcb->pid);

    // 1. Creamos el paquete (Asegurate de tener este op_code o similar en tu enum de utils.h)
    t_paquete* paquete = crear_paquete(ACTUALIZAR_CONTEXTO);

    // 2. Empaquetamos el PID para que la memoria sepa a qué proceso pertenece
    agregar_a_paquete(paquete, &(pcb->pid), sizeof(uint32_t));

    // 3. Empaquetamos TODOS los registros en orden estricto
    agregar_a_paquete(paquete, &(pcb->registros.pc), sizeof(uint32_t));
    agregar_a_paquete(paquete, &(pcb->registros.ax), sizeof(uint32_t));
    agregar_a_paquete(paquete, &(pcb->registros.bx), sizeof(uint32_t));
    agregar_a_paquete(paquete, &(pcb->registros.cx), sizeof(uint32_t));
    agregar_a_paquete(paquete, &(pcb->registros.dx), sizeof(uint32_t));
    agregar_a_paquete(paquete, &(pcb->registros.eax), sizeof(uint32_t));
    agregar_a_paquete(paquete, &(pcb->registros.ebx), sizeof(uint32_t));
    agregar_a_paquete(paquete, &(pcb->registros.ecx), sizeof(uint32_t));
    agregar_a_paquete(paquete, &(pcb->registros.edx), sizeof(uint32_t));
    agregar_a_paquete(paquete, &(pcb->registros.si), sizeof(uint32_t));
    agregar_a_paquete(paquete, &(pcb->registros.di), sizeof(uint32_t));
    // IMPORTANTE: Agregá acá SI y DI si los tenés en tu struct
    
    // 4. Enviamos y liberamos el paquete
    enviar_paquete(paquete, socket_memoria);
    eliminar_paquete(paquete);

    // 5. Esperamos el ACK (Confirmación) de la Memoria
    // Es buena práctica bloquearse esperando que Memoria confirme que guardó todo bien
    // antes de avisarle al Kernel que retome la planificación.
    op_code rta = recibir_operacion(socket_memoria);
    if (rta == CONTEXTO_ACTUALIZADO_OK) { // Agregá este op_code a tu enum
        log_info(logger, "Contexto guardado exitosamente en Memoria.");
    } else {
        log_error(logger, "Error: Memoria no pudo guardar el contexto del PID %d", pcb->pid);
    }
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