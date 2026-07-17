#ifndef MANAGER_IO_H
#define MANAGER_IO_H

#include <utils/utils.h>
#include <stdbool.h>
#include<commons/collections/list.h>
#include <semaphore.h>
#include "./pcb.h"

typedef struct {
    int socket;
    tipo_io tipo;
    bool libre;
} t_io;

//listas de io
extern t_list* lista_io_stdin;
extern t_list* lista_io_stdout;
extern t_list* lista_io_sleep;

extern pthread_mutex_t mutex_io_stdin;
extern pthread_mutex_t mutex_io_stdout;
extern pthread_mutex_t mutex_io_sleep;

extern sem_t sem_io_stdin_disponible;
extern sem_t sem_io_stdout_disponible;
extern sem_t sem_io_sleep_disponible;

extern int fd_cliente_kernel_Memory;

void inicializar_io();
void procesar_respuesta_io(t_pcb* pcb,t_buffer* buffer);
void finalizar_io_pcb(t_pcb* pcb);
void manejar_fin_io(t_pcb *pcb, int socket_cliente,t_buffer* buffer);
t_io* buscar_io_por_socket(t_list* listaIO, int socket_io);
void liberar_io(tipo_io tipo,int socket_io);
void inicializarGestionDeBlockeadosPorIO();

#endif