#ifndef SCHEDULER
#define SCHEDULER

void enviar_peticion_lectura(int socket, int offset_ms, int desplazamiento_buffer, int bytes_a_leer);
bool pedido_escritura(uint32_t dir_fisica_inicial, uint32_t total_bytes, void* datos_a_escribir);
void pedido_lectura(uint32_t pid, uint32_t direccion_fisica, uint32_t cantidad_bytes);
void atender_scheduler(int socket_scheduler);

#endif