#ifndef INSTRUCCIONES_H_
#define INSTRUCCIONES_H_

#include <commons/collections/list.h>
#include <stdint.h>
typedef struct {
    uint32_t pc;
    uint8_t ax;
    uint8_t bx;
    uint8_t cx;
    uint8_t dx;
    uint32_t eax;
    uint32_t ebx;
    uint32_t ecx;
    uint32_t edx;
    uint32_t si;
    uint32_t di;
} t_registros;

extern t_registros registros_cpu;

typedef enum {
    OP_SET,
    OP_SUM,
    OP_SUB,
    OP_JNZ,
    OP_IO_GEN_SLEEP,
    OP_MOV_IN,
    OP_MOV_OUT,
    OP_EXIT
} t_op_code_instruccion;

typedef struct {
    t_op_code_instruccion opcode;
    char** params; // Un array de strings para los parámetros
} t_instruccion;

typedef struct {
    uint32_t id;
    uint32_t direccion_base;
    uint32_t tamanio;
} t_segmento;

typedef struct {
    uint32_t pid;
    t_registros registros;
    t_list* tabla_segmentos;
} t_pcb;

extern t_pcb* pcb_actual;

typedef struct {
    uint32_t pid;
    uint32_t pc;
} t_solicitud_instruccion;

#endif /* INSTRUCCIONES_H_ */