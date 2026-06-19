#include "instrucciones/instrucciones.h"
#include "execute.h"
#include <commons/log.h>
#include <commons/string.h>
#include <stdlib.h>
#include "mmu/mmu.h"
#include "cpu.h"

void loguear_escritura_lectura(char* leer_escribir, uint32_t dir_fisica, char* valor) {
    log_info(logger, "PID: %d - Acción: %s - Dirección Física: %d - Valor: %s", pcb_actual->pid, leer_escribir, dir_fisica, valor);
}

int obtener_tamanio_registro(char* registro) {
    if(registro[0] == 'E' || registro[0] == 'S' || registro[0] == 'P' || (registro[0] == 'D' && registro[1] == 'I')) {
        return 4;
    }
    else {
        return 1;
    }
}

int obtener_direccion_fisica(uint32_t dir_logica, uint32_t bytes_a_operar) {
    
    t_direccion_logica_separada dir_split = separar_direccion(dir_logica, tam_max_segmento);
    
    if (verificar_segmentation_fault(dir_split, bytes_a_operar, pcb_actual->tabla_segmentos)) {
        log_error(logger, "SEGMENTATION FAULT en el proceso %d", pcb_actual->pid);
        // Acá deberías setear tu motivo de desalojo global
        // ej: motivo_actual = DESALOJO_SEG_FAULT;
        return -1; 
    }
    
    return traducir_a_fisica(dir_split, pcb_actual->tabla_segmentos);
}

void escribir_registro(char* nombre_registro, uint32_t valor) {
    if(strcmp(nombre_registro, "PC") == 0) {
        pcb_actual->registros.pc = valor;
    }
    else if(strcmp(nombre_registro, "AX") == 0) {
        pcb_actual->registros.ax = valor;
    }
    else if(strcmp(nombre_registro, "BX") == 0) {
        pcb_actual->registros.bx = valor;
    }
    else if(strcmp(nombre_registro, "CX") == 0) {
        pcb_actual->registros.cx = valor;
    }
    else if(strcmp(nombre_registro, "DX") == 0) {
        pcb_actual->registros.dx = valor;
    }
    else if(strcmp(nombre_registro, "EAX") == 0) {
        pcb_actual->registros.eax = valor;
    }
    else if(strcmp(nombre_registro, "EBX") == 0) {
        pcb_actual->registros.ebx = valor;
    }
    else if(strcmp(nombre_registro, "ECX") == 0) {
        pcb_actual->registros.ecx = valor;
    }
    else if(strcmp(nombre_registro, "EDX") == 0) {
        pcb_actual->registros.edx = valor;
    }
    else if(strcmp(nombre_registro, "SI") == 0) {
        pcb_actual->registros.si = valor;
    }
    else if(strcmp(nombre_registro, "DI") == 0) {
        pcb_actual->registros.di = valor;
    }

    return 0;
}

uint32_t leer_registro(char* nombre_registro) {
    if(strcmp(nombre_registro, "PC") == 0) {
        return pcb_actual->registros.pc;
    }
    else if(strcmp(nombre_registro, "AX") == 0) {
        return pcb_actual->registros.ax;
    }
    else if(strcmp(nombre_registro, "BX") == 0) {
        return pcb_actual->registros.bx;
    }
    else if(strcmp(nombre_registro, "CX") == 0) {
        return pcb_actual->registros.cx;
    }
    else if(strcmp(nombre_registro, "DX") == 0) {
        return pcb_actual->registros.dx;
    }
    else if(strcmp(nombre_registro, "EAX") == 0) {
        return pcb_actual->registros.eax;
    }
    else if(strcmp(nombre_registro, "EBX") == 0) {
        return pcb_actual->registros.ebx;
    }
    else if(strcmp(nombre_registro, "ECX") == 0) {
        return pcb_actual->registros.ecx;
    }
    else if(strcmp(nombre_registro, "EDX") == 0) {
        return pcb_actual->registros.edx;
    }
    else if(strcmp(nombre_registro, "SI") == 0) {
        return pcb_actual->registros.si;
    }
    else if(strcmp(nombre_registro, "DI") == 0) {
        return pcb_actual->registros.di;
    }

    return 0;
}

void aumentar_pc() {
    uint32_t valor_pc = leer_registro("PC");

    escribir_registro("PC", (valor_pc + 1));
    log_info(logger, "PC incrementado.");
}

void noop() {
    log_info(logger, "## PID: %d - Ejecutando: %s", pcb_actual->pid, "NOOP");
    sleep(1); // tiene que ser una cantidad en milisegundos, no un segundo entero
    aumentar_pc();
}

void set(char* registro, char* valor) {
    log_info(logger, "## PID: %d - Ejecutando: %s - %s %s", pcb_actual->pid, "SET", registro, valor);

    uint32_t valor_int = (uint32_t) atoi(valor);

    escribir_registro(registro, valor_int);

    aumentar_pc();
}

void mov_in(char* registro_destino) {
    log_info(logger, "## PID: %d - Ejecutando: %s - %s", pcb_actual->pid, "MOV_IN", registro_destino);
    // 1. Obtenemos qué vamos a leer
    uint32_t bytes_a_leer = obtener_tamanio_registro(registro_destino);
    
    // 2. Buscamos la dirección lógica cruda desde el registro SI de la CPU
    uint32_t dir_logica = pcb_actual->registros.si;
    uint32_t dir_fisica = 0;

    int resultado_traduccion = obtener_direccion_fisica(dir_logica, bytes_a_leer);
    
    if (resultado_traduccion == -1) {
        // El error de SEG FAULT ya se logueó en la MMU. 
        // Cortamos la ejecución de esta instrucción.
        return; 
    }
    dir_fisica = (uint32_t)resultado_traduccion;
    loguear_escritura_lectura("LEER", dir_fisica, registro_destino);

    log_info(logger, "Execute MOV_IN: Pidiendo %d bytes a la Dir Física %d", bytes_a_leer, dir_fisica);

    // 4. Operatoria de red (Petición a Memoria)
    t_paquete* paquete = crear_paquete(LECTURA_MEMORIA);
    agregar_a_paquete(paquete, &dir_fisica, sizeof(uint32_t));
    agregar_a_paquete(paquete, &bytes_a_leer, sizeof(uint32_t));
    
    enviar_paquete(paquete, fd_kernel_memory);
    eliminar_paquete(paquete);

    // 5. Recepción y guardado
    op_code rta = recibir_operacion(fd_kernel_memory);
    if (rta == LECTURA_OK) {
        t_buffer* buffer = recibir_buffer(fd_kernel_memory);
        
        uint32_t valor_leido = extraer_uint32_del_buffer(buffer); 
        eliminar_buffer(buffer);
        
        escribir_registro(registro_destino, valor_leido);
        log_info(logger, "MOV_IN exitoso. %s = %d", registro_destino, valor_leido);
    }
}

void mov_out(char* registro_origen) {
    log_info(logger, "## PID: %d - Ejecutando: %s - %s", pcb_actual->pid, "MOV_OUT", registro_origen);
    // 1. Obtenemos el tamaño y el valor exacto a escribir
    uint32_t bytes_a_escribir = obtener_tamanio_registro(registro_origen);
    uint32_t valor_a_escribir = leer_registro(registro_origen); 
    
    // 2. Buscamos la dirección lógica en DI (Destination Index)
    uint32_t dir_logica = pcb_actual->registros.di;
    uint32_t dir_fisica = 0;

    int resultado_traduccion = obtener_direccion_fisica(dir_logica, bytes_a_escribir);
    
    if (resultado_traduccion == -1) {
        return; // Hubo SEG_FAULT, cortamos la ejecución
    }
    dir_fisica = (uint32_t)resultado_traduccion;

    loguear_escritura_lectura("ESCRIBIR", dir_fisica, registro_origen);

    log_info(logger, "Execute MOV_OUT: Escribiendo el valor %d (%d bytes) en la Dir Física %d", 
             valor_a_escribir, bytes_a_escribir, dir_fisica);

    // 4. Operatoria de red (Petición de ESCRITURA)
    t_paquete* paquete = crear_paquete(ESCRITURA_MEMORIA);
    
    // Le mandamos a la Memoria dónde escribir, cuánto pesa, y la data real
    agregar_a_paquete(paquete, &dir_fisica, sizeof(uint32_t));
    agregar_a_paquete(paquete, &bytes_a_escribir, sizeof(uint32_t));
    agregar_a_paquete(paquete, &valor_a_escribir, bytes_a_escribir); 
    
    enviar_paquete(paquete, fd_kernel_memory);
    eliminar_paquete(paquete);

    // 5. Esperamos la confirmación (ACK) de la memoria
    op_code rta = recibir_operacion(fd_kernel_memory);
    if (rta == ESCRITURA_OK) {
        log_info(logger, "MOV_OUT exitoso.");
    } else {
        log_error(logger, "Fallo al escribir en memoria.");
    }
}

void sum(char* registro_destino, char* registro_origen) {
    log_info(logger, "## PID: %d - Ejecutando: %s - %s %s", pcb_actual->pid, "SUM", registro_destino, registro_origen);
    uint32_t valor_destino = leer_registro(registro_destino);
    uint32_t valor_origen = leer_registro(registro_origen);

    uint32_t resultado = valor_destino + valor_origen;

    escribir_registro(registro_destino, resultado);

    log_info(logger, "Ejecutado SUM: guardado %s + %s (%d) en %s", registro_destino, registro_origen, resultado, registro_destino);
    aumentar_pc();
}

void sub(char* registro_destino, char* registro_origen) {
    log_info(logger, "## PID: %d - Ejecutando: %s - %s %s", pcb_actual->pid, "SUB", registro_destino, registro_origen);
    uint32_t valor_destino = leer_registro(registro_destino);
    uint32_t valor_origen = leer_registro(registro_origen);

    uint32_t resultado = valor_destino - valor_origen;

    escribir_registro(registro_destino, resultado);

    log_info(logger, "Ejecutado SUB: guardado %s - %s (%d) en %s", registro_destino, registro_origen, resultado, registro_destino);
    aumentar_pc();
}

void jnz(char* registro, char* instruccion) {
    log_info(logger, "## PID: %d - Ejecutando: %s - %s %s", pcb_actual->pid, "JNZ", registro, instruccion);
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

void copy_mem(char* registro_tamanio) {
    log_info(logger, "## PID: %d - Ejecutando: %s - %s", pcb_actual->pid, "COPY_MEM", registro_tamanio);
    // 1. Averiguamos cuántos bytes copiar leyendo el contenido del registro pasado por parámetro
    uint32_t bytes_a_copiar = obtener_tamanio_registro(registro_tamanio);
    
    // 2. Buscamos ambas direcciones lógicas
    uint32_t dir_logica_origen = pcb_actual->registros.si;
    uint32_t dir_logica_destino = pcb_actual->registros.di;
    
    uint32_t dir_fisica_origen = 0;
    uint32_t dir_fisica_destino = 0;

    int resultado_origen = obtener_direccion_fisica(dir_logica_origen, bytes_a_copiar);
    if (resultado_origen == -1) return; // SEG FAULT en lectura
    dir_fisica_origen = (uint32_t)resultado_origen;

    loguear_escritura_lectura("LEER", dir_fisica_origen, "SI");

    int resultado_destino = obtener_direccion_fisica(dir_logica_destino, bytes_a_copiar);
    if (resultado_destino == -1) return; // SEG FAULT en escritura
    dir_fisica_destino = (uint32_t)resultado_destino;
    loguear_escritura_lectura("ESCRIBIR", dir_fisica_destino, "DI");

    log_info(logger, "Execute COPY_MEM: Copiando %d bytes desde la Dir Física %d hacia la Dir Física %d", 
             bytes_a_copiar, dir_fisica_origen, dir_fisica_destino);

    // ========================================================
    // ETAPA A: LEER DE LA MEMORIA ORIGEN
    // ========================================================
    t_paquete* paquete_lectura = crear_paquete(LECTURA_MEMORIA);
    agregar_a_paquete(paquete_lectura, &dir_fisica_origen, sizeof(uint32_t));
    agregar_a_paquete(paquete_lectura, &bytes_a_copiar, sizeof(uint32_t));
    
    enviar_paquete(paquete_lectura, fd_kernel_memory);
    eliminar_paquete(paquete_lectura);

    op_code rta_lectura = recibir_operacion(fd_kernel_memory);
    if (rta_lectura == LECTURA_OK) {
        t_buffer* buffer = recibir_buffer(fd_kernel_memory);
        
        // Reservamos un bloque de memoria temporal para guardar lo que llegó
        void* datos_temporales = malloc(bytes_a_copiar);
        extraer_de_buffer(buffer, datos_temporales, bytes_a_copiar);
        destruir_buffer(buffer);

        // ========================================================
        // ETAPA B: ESCRIBIR EN LA MEMORIA DESTINO
        // ========================================================
        t_paquete* paquete_escritura = crear_paquete(ESCRITURA_MEMORIA);
        agregar_a_paquete(paquete_escritura, &dir_fisica_destino, sizeof(uint32_t));
        agregar_a_paquete(paquete_escritura, &bytes_a_copiar, sizeof(uint32_t));
        
        // Adjuntamos el bloque de memoria que acabamos de leer
        agregar_a_paquete(paquete_escritura, datos_temporales, bytes_a_copiar);
        
        enviar_paquete(paquete_escritura, fd_kernel_memory);
        eliminar_paquete(paquete_escritura);
        
        // Ya lo metimos en el paquete, podemos liberar la caja temporal
        free(datos_temporales);

        op_code rta_escritura = recibir_operacion(fd_kernel_memory);
        if (rta_escritura == ESCRITURA_OK) {
            log_info(logger, "COPY_MEM exitoso.");
        } else {
            log_error(logger, "Fallo al escribir en la dirección de destino durante COPY_MEM.");
        }
    } else {
        log_error(logger, "Fallo al leer la dirección de origen durante COPY_MEM.");
    }
}

// SYSCALLS

void syscall_sleep_mem_free(uint32_t entero_a_enviar, t_syscalls sleep_mem_free) {
    if(sleep_mem_free == SLEEP)
        log_info(logger, "## PID: %d - Ejecutando: %s - %d", pcb_actual->pid, "SLEEP", entero_a_enviar);
    else {
        log_info(logger, "## PID: %d - Ejecutando: %s - %d", pcb_actual->pid, "MEM_FREE", entero_a_enviar);
    }

    aumentar_pc();

    // 2. Guardamos los registros actualizados en Memoria
    actualizar_contexto_en_memoria(pcb_actual, fd_kernel_memory);

    // 3. Armamos el paquete con el formato pedido: [codOp][Syscall][Datos_necesarios]
    t_paquete* paquete = crear_paquete(SYSCALL); // [codOp]

    t_syscalls codigo_syscall = sleep_mem_free;
    agregar_a_paquete(paquete, &codigo_syscall, sizeof(t_syscalls)); // [Syscall]

    // [Datos_necesarios] -> Siempre conviene mandar el PID primero
    agregar_a_paquete(paquete, &(pcb_actual->pid), sizeof(uint32_t));
    agregar_a_paquete(paquete, &sleep_mem_free, sizeof(uint32_t));

    // 4. Enviamos al Kernel Scheduler y limpiamos
    enviar_paquete(paquete, fd_kernel_scheduler);
    eliminar_paquete(paquete);

    // 5. Levantamos la bandera para romper el ciclo de instrucción
    desalojo_por_syscall = true;
}

void syscall_mutex(char* nombre_mutex, t_syscalls mutex_op) {
    if(mutex_op == MUTEX_LOCK) {
        log_info(logger, "## PID: %d - Ejecutando: %s - %s", pcb_actual->pid, "MUTEX_LOCK", nombre_mutex);
    }
    else if (mutex_op == MUTEX_UNLOCK) {
        log_info(logger, "## PID: %d - Ejecutando: %s - %s", pcb_actual->pid, "MUTEX_UNLOCK", nombre_mutex);
    }
    else {
        log_info(logger, "## PID: %d - Ejecutando: %s - %s", pcb_actual->pid, "MUTEX_CREATE", nombre_mutex);
    }

    // 1. PC++ y guardar contexto
    aumentar_pc();

    actualizar_contexto_en_memoria(pcb_actual, fd_kernel_memory);

    // 2. Armamos el paquete
    t_paquete* paquete = crear_paquete(SYSCALL); // [codOp]

    t_syscalls codigo_syscall = mutex_op;
    agregar_a_paquete(paquete, &codigo_syscall, sizeof(t_syscalls)); // [Syscall]

    // [Datos_necesarios]
    agregar_a_paquete(paquete, &(pcb_actual->pid), sizeof(uint32_t));
    
    // Al mandar strings, siempre hay que mandar el tamaño + 1 (por el \0)
    uint32_t longitud_nombre = strlen(nombre_mutex) + 1;
    agregar_a_paquete(paquete, &longitud_nombre, sizeof(uint32_t));
    agregar_a_paquete(paquete, nombre_mutex, longitud_nombre);

    // 3. Enviamos
    enviar_paquete(paquete, fd_kernel_scheduler);
    eliminar_paquete(paquete);
    
    // 4. Levantamos bandera
    desalojo_por_syscall = true;
}

void syscall_stdin_out(char* registro_dir_logica, char* registro_tamanio, t_syscalls in_out) {
    if(in_out == STDIN) {
        log_info(logger, "## PID: %d - Ejecutando: %s - %s %s", pcb_actual->pid, "STDIN", registro_dir_logica, registro_tamanio);
    }
    else {
        log_info(logger, "## PID: %d - Ejecutando: %s - %s %s", pcb_actual->pid, "STDOUT", registro_dir_logica, registro_tamanio);
    }

    // 1. PC++ y guardar contexto
    aumentar_pc();

    actualizar_contexto_en_memoria(pcb_actual, fd_kernel_memory);

    //obtener tamanio y direcciones
    uint32_t dir_logica = leer_registro(registro_dir_logica);
    uint32_t tamanio = leer_registro(registro_tamanio);

    uint32_t dir_fisica = obtener_direccion_fisica(dir_logica, tamanio);

    // 2. Armamos el paquete
    t_paquete* paquete = crear_paquete(SYSCALL); // [codOp]

    t_syscalls codigo_syscall = in_out;
    agregar_a_paquete(paquete, &codigo_syscall, sizeof(t_syscalls)); // [Syscall]

    // [Datos_necesarios] -> Siempre conviene mandar el PID primero
    agregar_a_paquete(paquete, &(pcb_actual->pid), sizeof(uint32_t));
    agregar_a_paquete(paquete, &dir_fisica, sizeof(uint32_t));
    agregar_a_paquete(paquete, &tamanio, sizeof(uint32_t));

    // 3. Enviamos
    enviar_paquete(paquete, fd_kernel_scheduler);
    eliminar_paquete(paquete);
    
    // 4. Levantamos bandera
    desalojo_por_syscall = true;
}

void syscall_mem_alloc(uint32_t id_segmento, uint32_t tamanio) {
    log_info(logger, "## PID: %d - Ejecutando: %s - %d %d", pcb_actual->pid, "MEM_ALLOC", id_segmento, tamanio);

    // 1. PC++ y guardar contexto
    aumentar_pc();

    actualizar_contexto_en_memoria(pcb_actual, fd_kernel_memory);

    // 2. Armamos el paquete
    t_paquete* paquete = crear_paquete(SYSCALL); // [codOp]

    t_syscalls codigo_syscall = MEM_ALLOC;
    agregar_a_paquete(paquete, &codigo_syscall, sizeof(t_syscalls)); // [Syscall]

    // [Datos_necesarios] -> Siempre conviene mandar el PID primero
    agregar_a_paquete(paquete, &(pcb_actual->pid), sizeof(uint32_t));
    agregar_a_paquete(paquete, &id_segmento, sizeof(uint32_t));
    agregar_a_paquete(paquete, &tamanio, sizeof(uint32_t));

    // 3. Enviamos
    enviar_paquete(paquete, fd_kernel_scheduler);
    eliminar_paquete(paquete);
    
    // 4. Levantamos bandera
    desalojo_por_syscall = true;
}

void syscall_init_proc(char* archivo_instrucciones, uint32_t prioridad) {
    log_info(logger, "## PID: %d - Ejecutando: %s - %s %d", pcb_actual->pid, "INIT_PROC", archivo_instrucciones, prioridad);

    // 1. PC++ y guardar contexto
    aumentar_pc();

    actualizar_contexto_en_memoria(pcb_actual, fd_kernel_memory);

    // 2. Armamos el paquete
    t_paquete* paquete = crear_paquete(SYSCALL); // [codOp]

    t_syscalls codigo_syscall = INIT_PROC;
    agregar_a_paquete(paquete, &codigo_syscall, sizeof(t_syscalls)); // [Syscall]

    // [Datos_necesarios] -> Siempre conviene mandar el PID primero
    agregar_a_paquete(paquete, &(pcb_actual->pid), sizeof(uint32_t));
    uint32_t longitud_nombre = strlen(archivo_instrucciones) + 1;
    agregar_a_paquete(paquete, &longitud_nombre, sizeof(uint32_t));
    agregar_a_paquete(paquete, archivo_instrucciones, longitud_nombre);
    agregar_a_paquete(paquete, &prioridad, sizeof(uint32_t));

    // 3. Enviamos
    enviar_paquete(paquete, fd_kernel_scheduler);
    eliminar_paquete(paquete);
    
    // 4. Levantamos bandera
    desalojo_por_syscall = true;
}

void syscall_exit() {
    log_info(logger, "## PID: %d - Ejecutando: %s", pcb_actual->pid, "EXIT");

    aumentar_pc();

    // 2. Guardamos los registros actualizados en Memoria
    actualizar_contexto_en_memoria(pcb_actual, fd_kernel_memory);

    // 3. Armamos el paquete con el formato pedido: [codOp][Syscall][Datos_necesarios]
    t_paquete* paquete = crear_paquete(SYSCALL); // [codOp]

    t_syscalls codigo_syscall = EXIT;
    agregar_a_paquete(paquete, &codigo_syscall, sizeof(t_syscalls)); // [Syscall]

    // [Datos_necesarios] -> Siempre conviene mandar el PID primero
    agregar_a_paquete(paquete, &(pcb_actual->pid), sizeof(uint32_t));

    // 4. Enviamos al Kernel Scheduler y limpiamos
    enviar_paquete(paquete, fd_kernel_scheduler);
    eliminar_paquete(paquete);

    // 5. Levantamos la bandera para romper el ciclo de instrucción
    desalojo_por_syscall = true;
}