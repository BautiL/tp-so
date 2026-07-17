#ifndef SCHEDULER
#define SCHEDULER

void enviar_peticion_lectura(uint32_t pid, int socket, int offset_ms, int bytes_a_leer);
void pedido_lectura(uint32_t pid, uint32_t direccion_logica, uint32_t cantidad_bytes);
bool pedido_escritura(uint32_t pid, uint32_t dir_logica_inicial, uint32_t total_bytes, void* datos_a_escribir);
void atender_scheduler(int socket_scheduler);

#endif