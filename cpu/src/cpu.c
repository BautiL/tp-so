#include <utils/hello.h>
#include <stdlib.h>
#include <stdio.h>
#include <commons/log.h>
#include <commons/config.h>
#include <utils/utils.h>
#include "fetch/fetch.h"
#include "check_interrupt/check.h"
#include "instrucciones/instrucciones.h"
#include "cpu.h"

bool desalojo_por_syscall = false;
bool desalojo_por_error = false;
t_list* lista_sticks = NULL;

void actualizar_contexto_en_memoria(t_pcb* pcb, int socket_memoria) {
    log_info(logger, "Enviando contexto actualizado a Memoria para el PID: %d", pcb->pid);

    t_paquete* paquete = crear_paquete(ACTUALIZAR_CONTEXTO);

    agregar_a_paquete(paquete, &(pcb->pid), sizeof(uint32_t));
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

    enviar_paquete(paquete, socket_memoria);
    eliminar_paquete(paquete);

    op_code rta = recibir_operacion(socket_memoria);
    if (rta == CONTEXTO_ACTUALIZADO_OK) {
        log_info(logger, "Contexto guardado exitosamente en Memoria.");
    } else {
        log_error(logger, "Error: Memoria no pudo guardar el contexto del PID %d", pcb->pid);
    }
}