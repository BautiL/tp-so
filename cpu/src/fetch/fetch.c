#include <stdlib.h>
#include "instrucciones/instrucciones.h"
#include "fetch.h"
#include "utils/utils.h"
#include "decode/decode.h"

char* pseudocodigo_prueba[] = {
    "SET AX 10",
    "SET BX 5",
    "SUM AX BX",   // AX debería quedar en 15
    "EXIT"         // Instrucción inventada para frenar el ciclo
};

fetch(/*fd_kernel_memory*/) {
    uint32_t pc_actual = pcb_actual->registros.PC;
    
    // Leemos la instrucción del array
    char* instruccion_leida = pseudocodigo_prueba[pc_actual];
    if(strcmp(instruccion_leida, "EXIT") == 0) {
        // Si la instrucción es EXIT, terminamos el proceso
        log_info(logger, "Proceso %d ha finalizado su ejecución", pcb_actual->pid);
        exit(0);
    }
    strdup(instruccion_leida);
    
    decode(instruccion_leida);
    
    /*t_solicitud_instruccion solicitud;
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
    }*/
}