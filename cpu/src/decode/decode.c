#include "instrucciones/instrucciones.h"
#include "execute/execute.h"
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
    else if(strcmp(instruccion_separada[0], "SLEEP") == 0) {
        if(chequear_cantidad(instruccion, 2)) {
            uint32_t cantidad_sleep = atoi(instruccion_separada[1]);
            
            syscall_sleep_mem_free(cantidad_sleep, SLEEP);
        }
        else {
            parametros_incorrectos();
        }
    }
    else if(strcmp(instruccion_separada[0], "MEM_FREE") == 0) {
        if(chequear_cantidad(instruccion, 2)) {
            uint32_t id_segmento = atoi(instruccion_separada[1]);
            
            syscall_sleep_mem_free(id_segmento, MEM_FREE);
        }
        else {
            parametros_incorrectos();
        }
    }
    else if(strcmp(instruccion_separada[0], "MUTEX_UNLOCK") == 0) {
        if(chequear_cantidad(instruccion, 2)) {
            char* nombre_mutex = instruccion_separada[1];
            
            syscall_mutex(nombre_mutex, MUTEX_UNLOCK);
        }
        else {
            parametros_incorrectos();
        }
    }
    else if(strcmp(instruccion_separada[0], "MUTEX_LOCK") == 0) {
        if(chequear_cantidad(instruccion, 2)) {
            char* nombre_mutex = instruccion_separada[1];
            
            syscall_mutex(nombre_mutex, MUTEX_LOCK);
        }
        else {
            parametros_incorrectos();
        }
    }
    else if(strcmp(instruccion_separada[0], "MUTEX_CREATE") == 0) {
        if(chequear_cantidad(instruccion, 2)) {
            char* nombre_mutex = instruccion_separada[1];
            
            syscall_mutex(nombre_mutex, MUTEX_CREATE);
        }
        else {
            parametros_incorrectos();
        }
    }
    else if(strcmp(instruccion_separada[0], "STDOUT") == 0) {
        if(chequear_cantidad(instruccion, 3)) {
            char* registro_dir_logica = instruccion_separada[1];
            char* registro_tamanio = instruccion_separada[2];
            
            syscall_stdin_out(registro_dir_logica, registro_tamanio, STDOUT);
        }
        else {
            parametros_incorrectos();
        }
    }
    else if(strcmp(instruccion_separada[0], "STDIN") == 0) {
        if(chequear_cantidad(instruccion, 3)) {
            char* registro_dir_logica = instruccion_separada[1];
            char* registro_tamanio = instruccion_separada[2];
            
            syscall_stdin_out(registro_dir_logica, registro_tamanio, STDIN);
        }
        else {
            parametros_incorrectos();
        }
    }
    else if(strcmp(instruccion_separada[0], "MEM_ALLOC") == 0) {
        if(chequear_cantidad(instruccion, 3)) {
            uint32_t id_segmento = atoi(instruccion_separada[1]);
            uint32_t tamanio = atoi(instruccion_separada[1]);
            
            syscall_mem_alloc(id_segmento, tamanio);
        }
        else {
            parametros_incorrectos();
        }
    }
    else if(strcmp(instruccion_separada[0], "INIT_PROC") == 0) {
        if(chequear_cantidad(instruccion, 3)) {
            char* archivo_instrucciones = instruccion_separada[1];
            uint32_t prioridad = atoi(instruccion_separada[2]);
            
            syscall_init_proc(archivo_instrucciones, prioridad);
        }
        else {
            parametros_incorrectos();
        }
    }
    else if(strcmp(instruccion_separada[0], "EXIT") == 0) {
        if(chequear_cantidad(instruccion, 1)) {
            
            syscall_exit();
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
    log_error(logger, "CANTIDAD DE PARAMETROS INCORRECTA");
}