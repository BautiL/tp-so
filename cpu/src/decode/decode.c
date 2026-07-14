#include "instrucciones/instrucciones.h"
#include "execute/execute.h"
#include "decode.h"
#include <commons/log.h>
#include <commons/string.h>
#include <stdlib.h>
#include "mmu/mmu.h"
#include "cpu.h"
#include <stdbool.h>

void decode(char* instruccion) {
    char** instruccion_separada = preparar_instruccion(instruccion);

    if (strcmp(instruccion_separada[0], "NOOP") == 0) {
        if (chequear_cantidad(instruccion_separada, 1)) noop();
        else parametros_incorrectos();
    }
    else if (strcmp(instruccion_separada[0], "SET") == 0) {
        if (chequear_cantidad(instruccion_separada, 3)) set(instruccion_separada[1], instruccion_separada[2]);
        else parametros_incorrectos();
    }
    else if (strcmp(instruccion_separada[0], "SUB") == 0) {
        if (chequear_cantidad(instruccion_separada, 3)) sub(instruccion_separada[1], instruccion_separada[2]);
        else parametros_incorrectos();
    }
    else if (strcmp(instruccion_separada[0], "MOV_IN") == 0) {
        if (chequear_cantidad(instruccion_separada, 2)) mov_in(instruccion_separada[1], true);
        else parametros_incorrectos();
    }
    else if (strcmp(instruccion_separada[0], "MOV_OUT") == 0) {
        if (chequear_cantidad(instruccion_separada, 2)) mov_out(instruccion_separada[1], true);
        else parametros_incorrectos();
    }
    else if (strcmp(instruccion_separada[0], "SUM") == 0) {
        if (chequear_cantidad(instruccion_separada, 3)) sum(instruccion_separada[1], instruccion_separada[2]);
        else parametros_incorrectos();
    }
    else if (strcmp(instruccion_separada[0], "JNZ") == 0) {
        if (chequear_cantidad(instruccion_separada, 3)) jnz(instruccion_separada[1], instruccion_separada[2]);
        else parametros_incorrectos();
    }
    else if (strcmp(instruccion_separada[0], "COPY_MEM") == 0) {
        if (chequear_cantidad(instruccion_separada, 2)) copy_mem(instruccion_separada[1], true);
        else parametros_incorrectos();
    }
    else if (strcmp(instruccion_separada[0], "SLEEP") == 0) {
        if (chequear_cantidad(instruccion_separada, 2)) syscall_sleep_mem_free((uint32_t)atoi(instruccion_separada[1]), SLEEP);
        else parametros_incorrectos();
    }
    else if (strcmp(instruccion_separada[0], "MEM_FREE") == 0) {
        if (chequear_cantidad(instruccion_separada, 2)) syscall_sleep_mem_free((uint32_t)atoi(instruccion_separada[1]), MEM_FREE);
        else parametros_incorrectos();
    }
    else if (strcmp(instruccion_separada[0], "MUTEX_UNLOCK") == 0) {
        if (chequear_cantidad(instruccion_separada, 2)) syscall_mutex(instruccion_separada[1], MUTEX_UNLOCK);
        else parametros_incorrectos();
    }
    else if (strcmp(instruccion_separada[0], "MUTEX_LOCK") == 0) {
        if (chequear_cantidad(instruccion_separada, 2)) syscall_mutex(instruccion_separada[1], MUTEX_LOCK);
        else parametros_incorrectos();
    }
    else if (strcmp(instruccion_separada[0], "MUTEX_CREATE") == 0) {
        if (chequear_cantidad(instruccion_separada, 2)) syscall_mutex(instruccion_separada[1], MUTEX_CREATE);
        else parametros_incorrectos();
    }
    else if (strcmp(instruccion_separada[0], "STDOUT") == 0) {
        if (chequear_cantidad(instruccion_separada, 3)) syscall_stdin_out(instruccion_separada[1], instruccion_separada[2], STDOUT);
        else parametros_incorrectos();
    }
    else if (strcmp(instruccion_separada[0], "STDIN") == 0) {
        if (chequear_cantidad(instruccion_separada, 3)) syscall_stdin_out(instruccion_separada[1], instruccion_separada[2], STDIN);
        else parametros_incorrectos();
    }
    else if (strcmp(instruccion_separada[0], "MEM_ALLOC") == 0) {
        if (chequear_cantidad(instruccion_separada, 3)) syscall_mem_alloc((uint32_t)atoi(instruccion_separada[1]), (uint32_t)atoi(instruccion_separada[2]));
        else parametros_incorrectos();
    }
    else if (strcmp(instruccion_separada[0], "INIT_PROC") == 0) {
        log_info(logger, "Instrucción INIT_PROC recibida con path: %s y tamaño: %s", instruccion_separada[1], instruccion_separada[2]);
        if (chequear_cantidad(instruccion_separada, 3)) syscall_init_proc(instruccion_separada[1], (uint32_t)atoi(instruccion_separada[2]));
        else parametros_incorrectos();
    }
    else if (strcmp(instruccion_separada[0], "EXIT") == 0) {
        if (chequear_cantidad(instruccion_separada, 1)) syscall_exit();
        else parametros_incorrectos();
    }
    else {
        log_error(logger, "Comando desconocido o string corrupto: [%s]", instruccion_separada[0]);
        desalojo_por_error = true;
    }
    string_array_destroy(instruccion_separada);
}

char** preparar_instruccion(char* instruccion) {
    return string_split(instruccion, " ");
}

bool chequear_cantidad(char** instruccion, int cantidadDebida) {
    int cantidad = string_array_size(instruccion);
    
    return (cantidad == cantidadDebida);
}

void parametros_incorrectos() {
    log_error(logger, "CANTIDAD DE PARAMETROS INCORRECTA");
}