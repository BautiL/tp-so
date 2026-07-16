#include <stdlib.h>
#include <string.h>
#include "instrucciones/instrucciones.h"
#include "fetch.h"
#include "utils/utils.h"
#include "decode/decode.h"
#include "cpu.h"

void fetch() {
    uint32_t pc_actual = pcb_actual->registros.pc;
    
    // 1. Armamos el paquete de solicitud
    t_paquete* paquete_solicitud = crear_paquete(SOLICITUD_INSTRUCCION);
    
    // Serializamos enviando la dirección de memoria de cada campo numérico
    agregar_a_paquete(paquete_solicitud, &(pcb_actual->pid), sizeof(uint32_t));
    agregar_a_paquete(paquete_solicitud, &pc_actual, sizeof(uint32_t));
    
    // 2. Enviamos la petición de instrucción al módulo Kernel
    enviar_paquete(paquete_solicitud, fd_kernel_memory);
    log_info(logger, "enviado pedido instruccion a kernel memory FD: %d", fd_kernel_memory);
    eliminar_paquete(paquete_solicitud);

    // 3. Recibimos el texto crudo
    op_code rta_memoria = recibir_operacion(fd_kernel_memory);

    if (rta_memoria == -1) {
        log_error(logger, "Error fatal de conexión con Kernel Memory. Abortando...");
        desalojo_por_error = true; // Esto rompe el while en el main
        return;
    }
    
    // Verificamos que sea la respuesta que esperamos
    if (rta_memoria == SOLICITUD_INSTRUCCION) {
        
        // 4. Ahora sí, el socket está alineado para leer el string
        char* instruccion = recibir_string(fd_kernel_memory);

        if (instruccion != NULL) {
            log_info(logger, "##PID: %u - FETCH - Program Counter: %u", pcb_actual->pid, pcb_actual->registros.pc);
            log_info(logger, "Texto crudo recibido: [%s]", instruccion);
            decode(instruccion);
            free(instruccion);
        }
    } else {
        log_error(logger, "Error: Se esperaba la instrucción pero llegó el opcode: %d", rta_memoria);
    }
}