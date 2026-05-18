#ifndef INSTRUCCION_CPU
#define INSTRUCCION_CPU

#include<commons/log.h>

void enviar_instruccion(int socket_cpu, char* instruccion);
char* obtener_instruccion(int pid, int pc);
void manejar_pedido_instruccion(int socket_cpu);
void atender_cpu(int socket_cpu);

#endif