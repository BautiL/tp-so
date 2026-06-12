#ifndef SCHEDULER
#define SCHEDULER

void pedido_escritura(int socket_kernel);
void pedido_lectura(int socket_kernel);
void devolver_espacio_libre(int socket_kernel);
//void manejar_pedido();
void atender_kernel(int socket_kernel);

#endif