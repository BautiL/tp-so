#include <utils/utils.h>
#include <commons/log.h>
#include "procesos.h"
#include "../logger/logger.h"
#include "../estructuras/estructuras.h"

char* obtener_instrucciones(char* path) {

    char path[100];
    t_list* instrucciones = list_create();

    //printf(path, "instruccion%d.txt");
    FILE* archivo = fopen(path, "r");

    if (archivo == NULL)
        return strdup("ERROR");

    char linea[256];
    int linea_actual = 0;

    while (fgets(linea, sizeof(linea), archivo)) {
        linea[strcspn(linea, "\n")] = '\0';

        strdup(linea);

        list_add(instrucciones, linea);

        linea_actual++;
    }

    fclose(archivo);

    return instrucciones;
}

void registrar_proceso(t_proceso* proceso){
    char* pid = string_itoa(proceso->pid);

    dictionary_put(
        memoria->procesos,
        pid,
        proceso
    );

    free(pid);
}

void eliminar_proceso(uint32_t pid){
    char* key = string_itoa(pid);

    t_proceso* proceso = dictionary_remove(memoria->procesos, key);

    if (proceso == NULL) {
        free(key);
        return;
    }

    //faltan estas funciones
    liberar_contexto(proceso->contexto);
    liberar_tabla_segmentos(proceso->tabla_segmentos);

    free(proceso);
    free(key);
}

t_proceso* buscar_proceso(uint32_t pid) {
    char* key = string_itoa(pid);

    t_proceso proceso = dictionary_get(memoria->procesos, key);

    free(key);

    return proceso;
}

void crear_proceso(uint32_t pid, char* path){
    
    //creo el contexto del proceso inicializando todos los registros y la tabla de segmentos
    t_contexto* contexto = malloc(sizeof(t_contexto));
    contexto->pc = 0;
    contexto->ax = 0;
    contexto->bx = 0;
    contexto->cx = 0;
    contexto->dx = 0;
    contexto->eax = 0;
    contexto->ebx = 0;
    contexto->ecx = 0;
    contexto->edx = 0;
    contexto->si = 0;
    contexto->di = 0;

    contexto->tabla_segmentos = dictionary_create(); //o list_create()
    
    //creo la estructura del proceso y asocio datos
    t_proceso* proceso = malloc(sizeof(t_proceso));
    proceso->pid = pid;
    proceso->path_codigo = path;
    proceso->instrucciones = list_create();
    proceso->contexto = contexto;
    proceso->suspendido = false;
    proceso->instrucciones = obtener_instrucciones(pid, path);

    //guardo el proceso en el dictionary de procesos con clave valor
    registrar_proceso(proceso);
}
