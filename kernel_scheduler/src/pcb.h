#ifndef PCB_H
#define PCB_H

#include <stdint.h>
#include <utils/utils.h>
typedef enum {
    NEW,
    READY,
    EXEC,
    BLOCK,
    SUSP_BLOCK,
    SUSP_READY,
    EXIT
} estado_proceso;
typedef struct {
    int pid;
    int prioridad;
    int prioridad_original;
//========Para IO============    
    int cantidad_de_Bytes; //paara stddout
    int milisegundos;//para sleep
    char* cadena_Bytes; //para stdout
    tipo_io tipo;//agregar en cpu, a la par de los atributos (Ejemplo, si cpu agrega milisegundos, tipo_io debe ser SLEEP))

    estado_proceso estado;
} t_pcb;

#endif