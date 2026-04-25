#include <stdlib.h>
#include "instrucciones/instrucciones.h"
#include "fetch.h"
#include "utils/utils.h"
#include "decode/decode.h"

fetch(fd_kernel_memory) {
    t_solicitud_instruccion solicitud;
    solicitud.pid = pcb_actual.pid;
    solicitud.pc = registros_cpu.pc;

    t_paquete paquete_solicitud = crear_paquete(SOLICITUD);
    agregar_a_paquete(paquete_solicitud, &solicitud.pid, sizeof(uint32_t));
    agregar_a_paquete(paquete_solicitud, &solicitud.pc, sizeof(uint32_t));
    enviar_paquete(paquete_solicitud, fd_kernel_memory);
    eliminar_paquete(paquete_solicitud);

    char* instruccion = recibir_string(fd_kernel_memory);

    if (instruccion != NULL) {
    decode(instruccion);
    free(instruccion);
    } else {
        log_error(logger, "Se desconectó la Memoria durante el Fetch");
    }
}