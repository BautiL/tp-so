#ifndef KERNEL_MEMORY_CONEXION
#define KERNEL_MEMORY_CONEXION
/*
#include<stdio.h>
#include<stdlib.h>

void atender_cpu(int socket_cpu) {}
void manejar_pedido_instruccion(int socket_cpu) {}
*/
#include <utils/utils.h>
#include <commons/log.h>
#include <commons/config.h>

void devolver_handshake(int socket_cliente);
void atender_cliente_nuevo(void* arg);
void atender_conexiones_multihilo(int fd_servidor);

#endif