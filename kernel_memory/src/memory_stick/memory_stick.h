#ifndef MEMORY_STICK
#define MEMORY_STICK

#include<commons/collections/dictionary.h>

void recibir_tamanio(int socket_memory_stick);
void recibir_bytes_lectura(int socket_memory_stick);
void atender_memory_stick(int socket_memory_stick);
void* pedir_datos_a_memory_stick(uint32_t pid, int direccion_fisica, uint32_t tamanio);
void escribir_datos_en_memory_stick(int dir_fisica_inicial, void* datos_a_escribir, uint32_t total_bytes, int pid);
t_info_stick* obtener_ms_por_direccion(int direccion_actual);

#endif