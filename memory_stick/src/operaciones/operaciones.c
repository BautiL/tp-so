#include "operaciones.h"
#include <string.h>
#include <stdlib.h>

extern void* espacio_memoria; // Para que reconozca la variable global del main

// Escritura: Copiamos los datos desde el buffer recibido hacia nuestro void*
void escribir(uint32_t dir_fisica, void* datos, uint32_t tamanio) {
    // casteamos a char* para que C nos deje sumar bytes exactos
    memcpy((char*)espacio_memoria + dir_fisica, datos, tamanio);
}

// Lectura: Copiamos desde nuestro void* hacia un buffer temporal para enviarlo
void* leer(uint32_t dir_fisica, uint32_t tamanio) {
    void* datos_leidos = malloc(tamanio);
    memcpy(datos_leidos, (char*)espacio_memoria + dir_fisica, tamanio);
    return datos_leidos; // Este puntero luego lo empaquetás y lo mandás por socket
}