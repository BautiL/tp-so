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