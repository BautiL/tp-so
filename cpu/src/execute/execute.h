#ifndef EXECUTE_H_
#define EXECUTE_H_

#include <stdint.h>

void noop();

void set(char* registro, char* valor);

void mov_in(char* registro_datos);

void mov_out(char* registro_datos);

void sum(char* destino, char* origen);

void sub(char* destino, char* origen);

void jnz(char* registro, char* instruccion);

void copy_mem(char* registro_tamanio);

void aumentar_pc();

void escribir_registro(char* nombre_registro, uint32_t valor);

uint32_t leer_registro(char* nombre_registro);

#endif /* EXECUTE_H_ */