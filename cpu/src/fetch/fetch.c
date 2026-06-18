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
    enviar_paquete(paquete_solicitud, fd_kernel_scheduler);
    eliminar_paquete(paquete_solicitud);

    // 3. Recibimos el texto crudo
    char* instruccion = recibir_string(fd_kernel_scheduler);

    if (instruccion != NULL) {
        log_info(logger, "##PID: %d - FETCH - Program Counter: %d", pcb_actual->registros.pid, pcb_actual->registros.pc);
        
        // Lo mandamos directo a decodificar
        decode(instruccion);
        
        // Liberamos la memoria que malloc reservó dentro de recibir_string
        free(instruccion);
    } else {
        log_error(logger, "Fallo de red durante el Fetch de la instrucción");
    }
}