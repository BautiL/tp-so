#include "operaciones.h"
#include <string.h>
#include <stdlib.h>
#include <pthread.h>

extern void* espacio_memoria; // Para que reconozca la variable global del main
extern pthread_mutex_t mutex_espacio_memoria; // Para que reconozca el mutex global del main

// Escritura: Copiamos los datos desde el buffer recibido hacia nuestro void*
void escribir(uint32_t dir_fisica, void* datos, uint32_t tamanio) {
    pthread_mutex_lock(&mutex_espacio_memoria);
    memcpy((char*)espacio_memoria + dir_fisica, datos, tamanio);
    pthread_mutex_unlock(&mutex_espacio_memoria);
}

// Lectura: Copiamos desde nuestro void* hacia un buffer temporal para enviarlo
void* leer(uint32_t dir_fisica, uint32_t tamanio) {
    void* datos_leidos = malloc(tamanio);
    pthread_mutex_lock(&mutex_espacio_memoria);
    memcpy(datos_leidos, (char*)espacio_memoria + dir_fisica, tamanio);
    pthread_mutex_unlock(&mutex_espacio_memoria);
    return datos_leidos;
}