#ifndef MEMORY_STICK
#define MEMORY_STICK

#include<commons/collections/dictionary.h>

//void inicializar_estructuras_memoria();
void recibir_tamanio(int socket_memory_stick);
void recibir_bytes_lectura(int socket_memory_stick);
void atender_memory_stick(int socket_memory_stick);
void* pedir_datos_a_memory_stick(uint32_t pid, int direccion_fisica, uint32_t tamanio);
void escribir_datos_en_memory_stick(int direccion_fisica, void* datos, uint32_t tamanio);
t_info_stick* obtener_ms_por_direccion(int direccion_actual);

#endif