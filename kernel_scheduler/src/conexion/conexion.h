#ifndef CONEXION_H
#define CONEXION_H

#include <utils/utils.h>
#include<pthread.h>
#include <semaphore.h>
#include<commons/log.h>
#include<commons/config.h>
#include <stdbool.h>
#include<commons/collections/list.h>
#include "./pcb.h"

extern int fd_cliente_kernel_Memory;
extern int fd_servidor_kernel;
extern int pid_counter;

extern t_list* procesos_creandose;
extern pthread_mutex_t mutex_procesos_creandose;
extern sem_t sem_memoria_disponible;
extern pthread_mutex_t mutex_envio_kernel_memory;

typedef struct {
    int socket;
} t_args;

void inicializar_listas_y_semaforos_auxiliares_de_conexion();

t_pcb* remover_pcb_por_pid(t_list* lista, int pid);
void* escuchar_kernel_memory(void* arg);
void conectarse_a_KernelMemory(t_config* config);
void iniciar_servidor_Kernel(t_config* config);
void *atender_cliente(void* args);
void limpiar_recursos(t_config *config);
t_config* iniciar_config(char* path_config);
t_log* iniciar_logger(void);
void intentar_compactar(void);
void esperar_si_compactando();

//Envio

void enviar_proceso_a_cpu(int cpu_socket, t_pcb* pcb);
void enviar_inicio_de_proceso_a_memoria(char* path, int pid);
void enviar_suspension_a_memoria(int pid);

#endif