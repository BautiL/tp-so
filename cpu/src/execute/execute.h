#ifndef EXECUTE_H_
#define EXECUTE_H_

#include <stdint.h>
#include "utils/utils.h"
#include "cpu.h"

void noop();

void set(char* registro, char* valor);

void mov_in(char* registro_datos, bool requiere_traduccion);

void mov_out(char* registro_datos, bool requiere_traduccion);

void sum(char* destino, char* origen);

void sub(char* destino, char* origen);

void jnz(char* registro, char* instruccion);

void copy_mem(char* registro_tamanio, bool requiere_traduccion);

void syscall_sleep_mem_free(uint32_t entero_a_enviar, t_syscalls sleep_mem_free);

void syscall_mutex(char* nombre_mutex, t_syscalls mutex_op);

void syscall_stdin_out(char* registro_dir_logica, char* registro_tamanio, t_syscalls in_out);

void syscall_mem_alloc(uint32_t id_segmento, uint32_t tamanio);

void syscall_init_proc(char* archivo_instrucciones, uint32_t prioridad);

void syscall_exit();

void aumentar_pc();

void escribir_registro(char* nombre_registro, uint32_t valor);

uint32_t leer_registro(char* nombre_registro);

#endif /* EXECUTE_H_ */