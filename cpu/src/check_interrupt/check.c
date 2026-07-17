#include "check.h"
#include "utils/utils.h"
#include "cpu.h"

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
    op_code operacion;

    // 1. Miramos el socket de reojo. 
    // DONTWAIT: Si no hay nada, devuelve -1 al instante y el ciclo sigue.
    // PEEK: Copia los datos pero los deja en el socket por si no nos sirven.
    int bytes = recv(fd_kernel_scheduler, &operacion, sizeof(op_code), MSG_PEEK | MSG_DONTWAIT);

    // 2. Si detectamos una interrupción en el "buzón"...
    if (bytes > 0 && (operacion == INTERRUPCION_FIN_DE_QUANTUM || 
                      operacion == INTERRUPCION_DESALOJO_POR_PRIORIDAD || 
                      operacion == INTERRUPCION_DESALOJO_POR_COMPACTACION)) {

        // 3. ¡Ahora sí la sacamos del socket de verdad!
        recv(fd_kernel_scheduler, &operacion, sizeof(op_code), MSG_WAITALL);

        // 4. Consumimos el resto del paquete
        t_buffer* buffer = recibir_buffer(fd_kernel_scheduler);
        uint32_t pid_a_interrumpir = extraer_uint32_del_buffer(buffer);
        eliminar_buffer(buffer);

        // 5. Chequeamos que sea para nosotros
        if (pid_a_interrumpir == pcb_actual->pid) {
            log_info(logger, "Atendiendo interrupción %d. Desalojando PID: %d", operacion, pcb_actual->pid);
            
            actualizar_contexto_en_memoria(pcb_actual, fd_kernel_memory);
            
            t_motivo_interrupcion motivo_mapeado;
            if (operacion == INTERRUPCION_FIN_DE_QUANTUM) motivo_mapeado = INT_QUANTUM;
            else if (operacion == INTERRUPCION_DESALOJO_POR_PRIORIDAD) motivo_mapeado = INT_DESALOJO_POR_PRIORIDAD;
            else motivo_mapeado = INT_DESALOJO_POR_COMPACTACION;
            
            devolver_interrupcion_al_kernel(pcb_actual->pid, motivo_mapeado, fd_kernel_scheduler);
            
            desalojar = true;
        } else {
            log_info(logger, "Interrupción descartada. Era para PID %d pero ejecuta PID %d", 
                     pid_a_interrumpir, pcb_actual->pid);
        }
    }

    return desalojar;
}