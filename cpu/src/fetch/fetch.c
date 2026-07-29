#include <stdlib.h>
#include <string.h>
#include "instrucciones/instrucciones.h"
#include "fetch.h"
#include "utils/utils.h"
#include "decode/decode.h"
#include "cpu.h"

void fetch() {
    uint32_t pc_actual = pcb_actual->registros.pc;
    
    // armamos paquete solicitud y enviamos a kernel memory para que nos devuelva la instrucción
    t_paquete* paquete_solicitud = crear_paquete(SOLICITUD_INSTRUCCION);
    agregar_a_paquete(paquete_solicitud, &(pcb_actual->pid), sizeof(uint32_t));
    agregar_a_paquete(paquete_solicitud, &pc_actual, sizeof(uint32_t));
    enviar_paquete(paquete_solicitud, fd_kernel_memory);
    log_info(logger, "enviado pedido instruccion a kernel memory FD: %d", fd_kernel_memory);
    eliminar_paquete(paquete_solicitud);

    op_code rta_memoria = recibir_operacion(fd_kernel_memory);

    if (rta_memoria == -1) {
        log_error(logger, "Error fatal de conexión con Kernel Memory. Abortando...");
        desalojo_por_error = true;
        return;
    }
    
    // verificamos que sea la respuesta que esperamos
    if (rta_memoria == SOLICITUD_INSTRUCCION) {
        char* instruccion = recibir_string(fd_kernel_memory);

        if (instruccion != NULL) {
            log_info(logger, "## PID: %u - FETCH - Program Counter: %u", pcb_actual->pid, pcb_actual->registros.pc);
            decode(instruccion);
            free(instruccion);
        }
    } else {
        log_error(logger, "Error: Se esperaba la instrucción pero llegó el opcode: %d", rta_memoria);
    }
}