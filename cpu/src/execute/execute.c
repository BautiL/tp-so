#include "instrucciones/instrucciones.h"
#include "execute.h"
#include <commons/log.h>
#include <commons/string.h>
#include <stdlib.h>

void escribir_registro(char* nombre_registro, uint32_t valor) {
    if(strcmp(nombre_registro, "PC") == 0) {
        registros_cpu.pc = valor;
    }
    else if(strcmp(nombre_registro, "AX") == 0) {
        registros_cpu.ax = valor;
    }
    else if(strcmp(nombre_registro, "BX") == 0) {
        registros_cpu.bx = valor;
    }
    else if(strcmp(nombre_registro, "CX") == 0) {
        registros_cpu.cx = valor;
    }
    else if(strcmp(nombre_registro, "DX") == 0) {
        registros_cpu.dx = valor;
    }
    else if(strcmp(nombre_registro, "EAX") == 0) {
        registros_cpu.eax = valor;
    }
    else if(strcmp(nombre_registro, "EBX") == 0) {
        registros_cpu.ebx = valor;
    }
    else if(strcmp(nombre_registro, "ECX") == 0) {
        registros_cpu.ecx = valor;
    }
    else if(strcmp(nombre_registro, "EDX") == 0) {
        registros_cpu.edx = valor;
    }
    else if(strcmp(nombre_registro, "SI") == 0) {
        registros_cpu.si = valor;
    }
    else if(strcmp(nombre_registro, "DI") == 0) {
        registros_cpu.di = valor;
    }

    return 0;
}

uint32_t leer_registro(char* nombre_registro) {
    if(strcmp(nombre_registro, "PC") == 0) {
        return registros_cpu.pc;
    }
    else if(strcmp(nombre_registro, "AX") == 0) {
        return registros_cpu.ax;
    }
    else if(strcmp(nombre_registro, "BX") == 0) {
        return registros_cpu.bx;
    }
    else if(strcmp(nombre_registro, "CX") == 0) {
        return registros_cpu.cx;
    }
    else if(strcmp(nombre_registro, "DX") == 0) {
        return registros_cpu.dx;
    }
    else if(strcmp(nombre_registro, "EAX") == 0) {
        return registros_cpu.eax;
    }
    else if(strcmp(nombre_registro, "EBX") == 0) {
        return registros_cpu.ebx;
    }
    else if(strcmp(nombre_registro, "ECX") == 0) {
        return registros_cpu.ecx;
    }
    else if(strcmp(nombre_registro, "EDX") == 0) {
        return registros_cpu.edx;
    }
    else if(strcmp(nombre_registro, "SI") == 0) {
        return registros_cpu.si;
    }
    else if(strcmp(nombre_registro, "DI") == 0) {
        return registros_cpu.di;
    }

    return 0;
}

void aumentar_pc() {
    uint32_t valor_pc = leer_registro("PC");

    escribir_registro("PC", (valor_pc + 1));
    log_info(logger, "PC incrementado.");
}

void noop() {
    sleep(1); // tiene que ser una cantidad en milisegundos, no un segundo entero
    aumentar_pc();
}

void set(char* registro, char* valor) {
    uint32_t valor_int = (uint32_t) atoi(valor);

    escribir_registro(registro, valor_int);

    log_info(logger, "Ejecutado SET: guardado %d en %s", valor_int, registro);
    aumentar_pc();
}

void mov_in(char* registro_datos) {
    uint32_t direccion_logica = leer_registro("SI");
    
    // 1. Falta MMU: Traducir direccion_logica a direccion_fisica
    // 2. Falta Red: Mandar a pedir a la Memoria el valor que está en esa direccion_fisica
    // 3. Recibir el valor (ej: uint32_t valor_leido)
    
    // 4. Recién ahí lo guardás en el registro destino
    // escribir_registro(registro_datos, valor_leido);

    log_info(logger, "Ejecutado MOV IN: Pendiente de implementar red/MMU");
    aumentar_pc();
}

void mov_out(char* registro_datos) {
    // falta MMU
    // comunicacion con kernel
    aumentar_pc();
}

void sum(char* registro_destino, char* registro_origen) {
    uint32_t valor_destino = leer_registro(registro_destino);
    uint32_t valor_origen = leer_registro(registro_origen);

    uint32_t resultado = valor_destino + valor_origen;

    escribir_registro(registro_destino, resultado);

    log_info(logger, "Ejecutado SUM: guardado %s + %s (%d) en %s", registro_destino, registro_origen, resultado, registro_destino);
    aumentar_pc();
}

void sub(char* registro_destino, char* registro_origen) {
    uint32_t valor_destino = leer_registro(registro_destino);
    uint32_t valor_origen = leer_registro(registro_origen);

    uint32_t resultado = valor_destino - valor_origen;

    escribir_registro(registro_destino, resultado);

    log_info(logger, "Ejecutado SUB: guardado %s - %s (%d) en %s", registro_destino, registro_origen, resultado, registro_destino);
    aumentar_pc();
}

void copy_mem(char* registro_tamanio) {
    uint32_t tamanio = leer_registro(registro_tamanio);

    uint32_t dir_origen = leer_registro("SI");
    uint32_t dir_destino = leer_registro("DI");

    // comunicacion con kernel

    aumentar_pc();
}

void jnz(char* registro, char* instruccion) {
    uint32_t num_instruccion = (uint32_t) atoi(instruccion);
    uint32_t valor_registro = leer_registro(registro);

    if(valor_registro != 0) {
        escribir_registro("PC", num_instruccion);
        log_info(logger, "Ejecutado JNZ: PC saltó a %d", num_instruccion);
    }
    else {
        log_info(logger, "JNZ no ejecutado: numero de instrucción %s es cero", instruccion);
        aumentar_pc();
    }

    escribir_registro(registro, num_instruccion);

    log_info(logger, "Ejecutado JNZ: guardado %d en %s", num_instruccion, registro); 
}