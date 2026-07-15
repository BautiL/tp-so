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
    EEXIT
} estado_proceso;

typedef enum{
    NO_BLOCK = 0,
    BLOCK_ESPERANDO_IO = 1,
    BLOCK_EJECUTANDO_IO = 2,
    BLOCK_ESPERANDO_MUTEX = 3
} t_estado_block;

typedef struct {
    int             pid;
    int             prioridad;
    int             prioridad_original;
//========Para IO============    
    int             cantidad_de_Bytes; //paara stddin
    uint32_t        registro_direccion_fisica;//Direccion fisica
    int             milisegundos;//para sleep
    char*           cadena_Bytes; //para stdout

    tipo_io         tipo_de_io;//agregar al momento de la syscall de cpu, a la par de los atributos (Ejemplo, si cpu agrega milisegundos, tipo_io debe ser SLEEP)
    t_estado_block  estado_de_bloqueo;
    int             tiempo_suspendido;
    int             ciclo_bloqueo;
    int             socket_io_asignada; 
    estado_proceso  estado;
    bool            suspension_cancelada;
    bool            esperando_memoria;
} t_pcb;

#endif