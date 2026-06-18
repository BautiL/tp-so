#include "operaciones.h"

void escribir(int dir_fisica, int datos[]) {
    int i = 0;
    while(datos[i] != -1) {
        espacio_memoria[dir_fisica + i] = datos[i];
        i++;
    }
}

int leer(int dir_fisica, int cantidad) {
    int i = 0;
    int bytes = 0;
    while(i < cantidad) {
        bytes += sizeof(espacio_memoria[dir_fisica + i]);
        i++;
    }
    return bytes;
}