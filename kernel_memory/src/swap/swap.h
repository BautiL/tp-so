#ifndef SWAP
#define SWAP

void recibir_info(int socket_swap);
void atender_swap(int socket_swap);
bool mover_segmento_a_swap(t_segmento* segmento);
void restaurar_segmento_desde_swap(t_segmento* segmento);
void mover_a_kernel(int socket_swap);

#endif