#ifndef MEMORY_STICK
#define MEMORY_STICK

#include<commons/collections/dictionary.h>

//void inicializar_estructuras_memoria();
void recibir_tamanio(int socket_memory_stick);
void recibir_bytes_lectura(int socket_memory_stick);
void atender_memory_stick(int socket_memory_stick);
t_info_stick* obtener_ms_por_direccion(int direccion_actual);

#endif