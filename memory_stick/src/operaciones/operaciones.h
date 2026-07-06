#ifndef OPERACIONES_H_
#define OPERACIONES_H_

#include <stdint.h>

void escribir(uint32_t dir_fisica, void* datos, uint32_t tamanio);
void* leer(uint32_t dir_fisica, uint32_t tamanio);

#endif /* OPERACIONES_H_ */