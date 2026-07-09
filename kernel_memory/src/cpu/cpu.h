#ifndef CPU
#define CPU

#include<commons/log.h>

void enviar_instruccion(int socket, char* instruccion);
char* obtener_instruccion(int pid, int pc);
void manejar_pedido_instruccion(int socket_cpu);
void enviar_contexto(int socket_cpu, int pid);
void actualizar_contexto(int socket_cpu, t_buffer* buffer);
void enviar_info_ms(int socket_cpu, uint32_t direccion_fisica);
char* obtener_instruccion(int pid, int pc);
void atender_cpu(int socket_cpu);

#endif