#ifndef CPU_H_
#define CPU_H_

#include <utils/hello.h>
#include <stdlib.h>
#include <stdio.h>
#include <commons/log.h>
#include <commons/config.h>
#include <commons/collections/list.h>
#include <utils/utils.h>
#include "fetch/fetch.h"
#include "check_interrupt/check.h"
#include "instrucciones/instrucciones.h"

extern t_log* logger;

extern int fd_kernel_scheduler;
extern int fd_kernel_memory;
extern int fd_memory_stick;

extern uint32_t tam_max_segmento;
extern t_pcb* pcb_actual;
extern bool desalojo_por_syscall;
extern bool desalojo_por_error;

// Tus nuevas variables globales reemplazan a TAM_STICK y fd_memory_stick
extern t_list* lista_sticks;

void actualizar_contexto_en_memoria(t_pcb* pcb, int socket_memoria);

#endif