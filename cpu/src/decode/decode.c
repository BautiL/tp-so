#include "../instrucciones/instrucciones.h"
#include "../execute/execute.h"
#include <commons/log.h>
#include <commons/string.h>
#include <stdlib.h>
#include "mmu/mmu.h"
#include "cpu.h"

void decode(char* instruccion) {
    char** instruccion_separada = preparar_instruccion(instruccion);

    if(strcmp(instruccion_separada[0], "NOOP") == 0) {
        if(chequear_cantidad(instruccion, 1)) {
            noop();
        }
        else {
            parametros_incorrectos();
        }
    }
    else if(strcmp(instruccion_separada[0], "SET") == 0) {
        if(chequear_cantidad(instruccion, 3)) {
            set(instruccion_separada[1], instruccion_separada[2]);
        }
        else {
            parametros_incorrectos();
        }
    }
    else if(strcmp(instruccion_separada[0], "SUB") == 0) {
        if(chequear_cantidad(instruccion, 3)) {
            sub(instruccion_separada[1], instruccion_separada[2]);
        }
        else {
            parametros_incorrectos();
        }
    }
    else if(strcmp(instruccion_separada[0], "MOV_IN") == 0) {
        if(chequear_cantidad(instruccion, 2)) {
            char* registro_destino = instruccion_separada[1];
                
            mov_in(registro_destino); 
        }
        else {
            parametros_incorrectos();
        }
    }
    else if(strcmp(instruccion_separada[0], "MOV_OUT") == 0) {
        if(chequear_cantidad(instruccion, 2)) {
            char* registro_origen = instruccion_separada[1];
            
            mov_out(registro_origen);
        }
        else {
            parametros_incorrectos();
        }
    }
    else if(strcmp(instruccion_separada[0], "SUM") == 0) {
        if(chequear_cantidad(instruccion, 3)) {
            sum(instruccion_separada[1], instruccion_separada[2]);
        }
        else {
            parametros_incorrectos();
        }
    }
    else if(strcmp(instruccion_separada[0], "JNZ") == 0) {
        if(chequear_cantidad(instruccion, 3)) {
            jnz(instruccion_separada[1], instruccion_separada[2]);
        }
        else {
            parametros_incorrectos();
        }
    }
    else if(strcmp(instruccion_separada[0], "COPY_MEM") == 0) {
        if(chequear_cantidad(instruccion, 2)) {
            char* registro_tamanio = instruccion_separada[1];
            
            copy_mem(registro_tamanio);
        }
        else {
            parametros_incorrectos();
        }
    }
}

char** preparar_instruccion(char* instruccion) {
    string_to_upper(instruccion);
    return string_split(instruccion, " ");
}

bool chequear_cantidad(char** instruccion, int cantidadDebida) {
    int cantidad = string_array_size(instruccion);
    
    return (cantidad == cantidadDebida);
}

void parametros_incorrectos() {
    log_info(logger, "CANTIDAD DE PARAMETROS INCORRECTA");
}