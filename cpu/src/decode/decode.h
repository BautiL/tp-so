#ifndef EXECUTE_H_
#define EXECUTE_H_

#include <stdint.h>

void decode(char* instruccion);
char** preparar_instruccion(char* instruccion);
bool chequear_cantidad(char** instruccion, int cantidadDebida);
void parametros_incorrectos();

#endif /* DECODE_H_ */