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

void escribir_valor_registro(char* nombre_registro, uint32_t valor) {
    escribir_registro(nombre_registro, valor);
}

uint32_t leer_valor_registro(char* nombre_registro) {
    return leer_registro(nombre_registro);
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
    
    t_direccion_logica_separada dir_split = separar_direccion(dir_logica, tam_max_segmento); // Ojo que tam_max_segmento lo manda Kernel Memory
    
    if (verificar_segmentation_fault(dir_split, bytes_a_operar, pcb_actual->tabla_segmentos)) {
        log_error(logger, "SEGMENTATION FAULT en el proceso %d", pcb_actual->pid);
        
        // 1. Guardamos el contexto actual en el Kernel Memory
        actualizar_contexto_en_memoria(pcb_actual, fd_kernel_memory);
        
        // 2. Armamos el paquete para avisarle al Scheduler que este proceso murió
        t_paquete* paquete = crear_paquete(DESALOJO_POR_SEG_FAULT); // Usá el enum que tengas definido
        agregar_a_paquete(paquete, &(pcb_actual->pid), sizeof(uint32_t));
        enviar_paquete(paquete, fd_kernel_scheduler);
        eliminar_paquete(paquete);
        
        // 3. Levantamos una bandera global para frenar el ciclo de la CPU
        desalojo_por_error = true; 
        
        // 4. Retornamos -1 para que la instrucción (MOV_IN, COPY_MEM) aborte su ejecución local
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

    return;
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

t_info_stick* buscar_stick_por_direccion(uint32_t dir_fisica) {
    
    // 1. Buscamos en nuestra lista local primero (¡Súper rápido!)
    for (int i = 0; i < list_size(lista_sticks); i++) {
        t_info_stick* stick = list_get(lista_sticks, i);
        if (dir_fisica >= stick->base && dir_fisica < stick->limite) {
            return stick; // ¡Lo encontramos!
        }
    }

    // =================================================================
    // 2. SI LLEGAMOS ACÁ, NO TENEMOS EL STICK. SE LO PEDIMOS AL KERNEL.
    // =================================================================
    log_info(logger, "Stick desconocido para la dir %d. Consultando al Kernel Memory...", dir_fisica);

    t_paquete* paquete = crear_paquete(CONSULTA_STICK_POR_DIRECCION);
    agregar_a_paquete(paquete, &dir_fisica, sizeof(uint32_t));
    enviar_paquete(paquete, fd_kernel_memory);
    eliminar_paquete(paquete);

    op_code rta = recibir_operacion(fd_kernel_memory);
    
    if (rta == RESPUESTA_STICK_INFO) {
        t_buffer* buffer = recibir_buffer(fd_kernel_memory);
        
        // El Kernel nos manda todos los datos para conectarnos
        char* ip_nuevo_stick = extraer_string_de_buffer(buffer);
        char* puerto_nuevo_stick = extraer_string_de_buffer(buffer);
        uint32_t base = extraer_uint32_del_buffer(buffer);
        uint32_t limite = extraer_uint32_del_buffer(buffer);
        uint32_t tamanio = extraer_uint32_del_buffer(buffer);
        eliminar_buffer(buffer);

        // 3. ¡Nos conectamos en vivo al nuevo módulo!
        int nuevo_fd = crear_conexion(ip_nuevo_stick, puerto_nuevo_stick);
        
        if (nuevo_fd != -1) {
            /* Opcional: Mandarle un Handshake_CPU al nuevo stick
            op_code id = HANDSHAKE_CPU;
            send(nuevo_fd, &id, sizeof(op_code), 0);
            op_code rta_hs = recibir_operacion(fd_memory_stick);
            if (rta_hs != HANDSHAKE_OK) {
                log_warning(logger, "El Memory Stick no respondió el handshake correctamente.");
            }*/

            // 4. Lo registramos en nuestra lista global para no tener que volver a preguntar
            t_info_stick* nuevo_stick = malloc(sizeof(t_info_stick));
            nuevo_stick->socket_fd = nuevo_fd;
            nuevo_stick->base = base;
            nuevo_stick->limite = limite;
            nuevo_stick->tamanio = tamanio;
            // Podrías ponerle un ID autoincremental local
            nuevo_stick->id = list_size(lista_sticks); 
            
            list_add(lista_sticks, nuevo_stick);
            
            log_info(logger, "Nuevo Stick conectado exitosamente y agregado al mapa.");
            
            // Liberamos la memoria de los strings que nos mandó el Kernel
            free(ip_nuevo_stick);
            free(puerto_nuevo_stick);

            return nuevo_stick;
        } else {
            log_error(logger, "El Kernel dio la IP del Stick pero la conexión falló.");
            free(ip_nuevo_stick);
            free(puerto_nuevo_stick);
            return NULL;
        }
    } else {
        // Si el Kernel responde ERROR_DIRECCION_INVALIDA, significa que literal no hay RAM suficiente
        log_error(logger, "El Kernel informó que la dirección %d no existe físicamente.", dir_fisica);
        return NULL;
    }
}

void* leer_memoria_consolidada(uint32_t dir_fisica_inicial, uint32_t total_bytes_a_leer) {
    void* buffer_consolidado = malloc(total_bytes_a_leer);
    
    uint32_t bytes_restantes = total_bytes_a_leer;
    uint32_t dir_actual = dir_fisica_inicial;
    uint32_t bytes_ya_leidos = 0;

    while (bytes_restantes > 0) {
        
        // 1. ENRUTAMIENTO
        t_info_stick* stick_actual = buscar_stick_por_direccion(dir_actual);
        
        if (stick_actual == NULL) {
            log_error(logger, "Falla física: La dirección %d no existe en ningún Memory Stick.", dir_actual);
            
            // -- MANEJO DE ERROR FATAL --
            free(buffer_consolidado); // 1. Liberar memoria
            
            // 2. Desalojar
            actualizar_contexto_en_memoria(pcb_actual, fd_kernel_memory);
            
            t_paquete* paquete_error = crear_paquete(DESALOJO_ERROR_FISICO); // (Ajustá este enum al tuyo)
            agregar_a_paquete(paquete_error, &(pcb_actual->pid), sizeof(uint32_t));
            enviar_paquete(paquete_error, fd_kernel_scheduler);
            eliminar_paquete(paquete_error);
            
            desalojo_por_error = true; 
            
            // 3. Abortar
            return NULL; 
        }

        // 2. MATEMÁTICA NUEVA
        uint32_t espacio_libre_en_stick = stick_actual->limite - dir_actual;
        
        uint32_t bytes_a_pedir_ahora;
        if (bytes_restantes < espacio_libre_en_stick) {
            bytes_a_pedir_ahora = bytes_restantes;
        } else {
            bytes_a_pedir_ahora = espacio_libre_en_stick;
        }

        log_info(logger, "Fragmento: Pidiendo %d bytes a la dir %d (Stick ID: %d)", 
                 bytes_a_pedir_ahora, dir_actual, stick_actual->id);

        uint32_t offset_local = dir_actual - stick_actual->base;

        // 3. OPERATORIA DE RED
        t_paquete* paquete = crear_paquete(LECTURA_MEMORIA);
        agregar_a_paquete(paquete, &(pcb_actual->pid), sizeof(uint32_t));
        agregar_a_paquete(paquete, &offset_local, sizeof(uint32_t));
        agregar_a_paquete(paquete, &bytes_a_pedir_ahora, sizeof(uint32_t));
        
        enviar_paquete(paquete, stick_actual->socket_fd); 
        eliminar_paquete(paquete);

        // ==========================================================
        // 4. RECIBIMOS LA RESPUESTA REAL Y CONSOLIDAMOS
        // ==========================================================
        op_code rta = recibir_operacion(stick_actual->socket_fd);
        
        if (rta == LECTURA_OK) {
            t_buffer* buffer = recibir_buffer(stick_actual->socket_fd);
            
            // 1. Extraemos los metadatos en el MISMO ORDEN que los metió el Stick
            uint32_t pid_recibido = extraer_uint32_del_buffer(buffer);
            uint32_t tamanio_recibido = extraer_uint32_del_buffer(buffer);
            
            // 2. Ahora sí, el puntero del buffer está parado en los datos reales
            void* fragmento_recibido = malloc(bytes_a_pedir_ahora);
            extraer_de_buffer(buffer, fragmento_recibido, bytes_a_pedir_ahora);
            eliminar_buffer(buffer);
            
            memcpy((char*)buffer_consolidado + bytes_ya_leidos, fragmento_recibido, bytes_a_pedir_ahora);
            free(fragmento_recibido);
            
        } else {
            log_error(logger, "Error al leer del Memory Stick ID %d", stick_actual->id);
            
            // -- MANEJO DE ERROR FATAL (Idéntico al de arriba) --
            free(buffer_consolidado);
            actualizar_contexto_en_memoria(pcb_actual, fd_kernel_memory);
            
            t_paquete* paquete_error = crear_paquete(DESALOJO_ERROR_FISICO);
            agregar_a_paquete(paquete_error, &(pcb_actual->pid), sizeof(uint32_t));
            enviar_paquete(paquete_error, fd_kernel_scheduler);
            eliminar_paquete(paquete_error);
            
            desalojo_por_error = true;
            return NULL;
        }

        // Actualización para la siguiente vuelta
        bytes_restantes -= bytes_a_pedir_ahora;
        dir_actual += bytes_a_pedir_ahora; 
        bytes_ya_leidos += bytes_a_pedir_ahora;
    }

    return buffer_consolidado;
}

void escribir_memoria_consolidada(uint32_t dir_fisica_inicial, void* datos_a_escribir, uint32_t total_bytes) {
    uint32_t bytes_restantes = total_bytes;
    uint32_t dir_actual = dir_fisica_inicial;
    uint32_t bytes_ya_enviados = 0;

    while (bytes_restantes > 0) {
        
        // 1. ENRUTAMIENTO: Buscamos qué stick tiene esta dirección
        t_info_stick* stick_actual = buscar_stick_por_direccion(dir_actual);
        
        if (stick_actual == NULL) {
            log_error(logger, "Falla física: La dirección %d no existe para escribir.", dir_actual);
            // -- MANEJO DE ERROR FATAL (Idéntico al de arriba) --
            actualizar_contexto_en_memoria(pcb_actual, fd_kernel_memory);
            
            t_paquete* paquete_error = crear_paquete(DESALOJO_ERROR_FISICO);
            agregar_a_paquete(paquete_error, &(pcb_actual->pid), sizeof(uint32_t));
            enviar_paquete(paquete_error, fd_kernel_scheduler);
            eliminar_paquete(paquete_error);
            
            desalojo_por_error = true;
            return;
        }

        // 2. MATEMÁTICA: Vemos cuánto podemos meter en este stick
        uint32_t espacio_libre_en_stick = stick_actual->limite - dir_actual;
        
        uint32_t bytes_a_enviar_ahora;
        if (bytes_restantes < espacio_libre_en_stick) {
            bytes_a_enviar_ahora = bytes_restantes;
        } else {
            bytes_a_enviar_ahora = espacio_libre_en_stick;
        }

        log_info(logger, "Escribiendo fragmento: %d bytes en la dir %d (Stick ID: %d)", 
                 bytes_a_enviar_ahora, dir_actual, stick_actual->id);

        // 3. REBANADO: Copiamos solo la porción de datos que nos toca enviar ahora
        void* fragmento_a_enviar = malloc(bytes_a_enviar_ahora);
        memcpy(fragmento_a_enviar, (char*)datos_a_escribir + bytes_ya_enviados, bytes_a_enviar_ahora);

        uint32_t offset_local = dir_actual - stick_actual->base;

        // 4. OPERATORIA DE RED: Armamos el paquete y lo mandamos a este stick
        t_paquete* paquete = crear_paquete(ESCRITURA_MEMORIA);
        agregar_a_paquete(paquete, &offset_local, sizeof(uint32_t));
        agregar_a_paquete(paquete, &bytes_a_enviar_ahora, sizeof(uint32_t));
        agregar_a_paquete(paquete, fragmento_a_enviar, bytes_a_enviar_ahora); // Adjuntamos los datos
        
        enviar_paquete(paquete, stick_actual->socket_fd);
        eliminar_paquete(paquete);
        free(fragmento_a_enviar); // Ya lo metimos en el paquete, lo liberamos

        // 5. ESPERAMOS CONFIRMACIÓN
        op_code rta = recibir_operacion(stick_actual->socket_fd);
        if (rta != ESCRITURA_OK) {
            log_error(logger, "Fallo al confirmar escritura en Memory Stick ID %d", stick_actual->id);
            log_warning(logger, "Respuesta: %d.", rta);
            
            // -- MANEJO DE ERROR FATAL (Replicado) --
            actualizar_contexto_en_memoria(pcb_actual, fd_kernel_memory);
            
            t_paquete* paquete_error = crear_paquete(DESALOJO_ERROR_FISICO);
            agregar_a_paquete(paquete_error, &(pcb_actual->pid), sizeof(uint32_t));
            enviar_paquete(paquete_error, fd_kernel_scheduler);
            eliminar_paquete(paquete_error);
            
            desalojo_por_error = true;
            return;
        }

        // 6. Actualizamos variables para la siguiente vuelta
        bytes_restantes -= bytes_a_enviar_ahora;
        dir_actual += bytes_a_enviar_ahora;
        bytes_ya_enviados += bytes_a_enviar_ahora;
    }
}

void aumentar_pc() {
    uint32_t valor_pc = leer_registro("PC");

    escribir_registro("PC", (valor_pc + 1));
    log_info(logger, "PC incrementado.");
}

void noop() {
    log_info(logger, "## PID: %d - Ejecutando: %s", pcb_actual->pid, "NOOP");
    aumentar_pc();
}

void set(char* registro, char* valor) {
    log_info(logger, "## PID: %d - Ejecutando: %s - %s %s", pcb_actual->pid, "SET", registro, valor);

    uint32_t valor_int = (uint32_t) atoi(valor);

    escribir_registro(registro, valor_int);

    if(!strcmp(registro, "PC")==0) {
        aumentar_pc();
    }
    
}

void mov_in(char* registro_destino, bool requiere_traduccion) {
    uint32_t bytes_a_leer = obtener_tamanio_registro(registro_destino);
    uint32_t dir_logica = pcb_actual->registros.si;
    uint32_t dir_fisica = 0;

    // 1. Traducción (MMU)
    if (requiere_traduccion) {
        int resultado_traduccion = obtener_direccion_fisica(dir_logica, bytes_a_leer);
        if (resultado_traduccion == -1) return; // Hubo SEG_FAULT, cortamos ejecución
        dir_fisica = (uint32_t)resultado_traduccion;
    } else {
        dir_fisica = dir_logica; // Si no hay paginación/segmentación, la lógica es la física
    }

    // 2. MAGIA: Lectura consolidada (1 o N Memory Sticks, la función lo resuelve)
    void* datos_crudos = leer_memoria_consolidada(dir_fisica, bytes_a_leer);
    if (datos_crudos == NULL) return; // Falló la lectura física

    // 3. Convertimos los bytes crudos a un número (rellenando con ceros si es de 1 byte)
    uint32_t valor_final = 0;
    memcpy(&valor_final, datos_crudos, bytes_a_leer);
    free(datos_crudos); // ¡No te olvides de liberar la memoria temporal!

    // 4. Guardamos en la CPU
    escribir_valor_registro(registro_destino, valor_final);
    
    log_info(logger, "MOV_IN exitoso. Se guardó %d en %s", valor_final, registro_destino);

    if(!strcmp(registro_destino, "PC")==0) {
        aumentar_pc();
    }
}

void mov_out(char* registro_origen, bool requiere_traduccion) {
    log_warning(logger, "DEBUG MMU: DI vale %d | tam_max_segmento vale %d", 
            pcb_actual->registros.di, tam_max_segmento);
    uint32_t bytes_a_escribir = obtener_tamanio_registro(registro_origen);
    uint32_t valor_a_escribir = leer_valor_registro(registro_origen);
    
    uint32_t dir_logica = pcb_actual->registros.di;
    uint32_t dir_fisica = 0;

    // 1. Traducción (MMU)
    if (requiere_traduccion) {
        int resultado_traduccion = obtener_direccion_fisica(dir_logica, bytes_a_escribir);
        if (resultado_traduccion == -1) return; // Hubo SEG_FAULT
        dir_fisica = (uint32_t)resultado_traduccion;
    } else {
        dir_fisica = dir_logica;
    }

    // 2. MAGIA: Escritura consolidada
    // Le pasamos la dirección de memoria de nuestra variable local 'valor_a_escribir'
    escribir_memoria_consolidada(dir_fisica, &valor_a_escribir, bytes_a_escribir);

    log_info(logger, "MOV_OUT exitoso. Se escribió %d en Dir Física %d", valor_a_escribir, dir_fisica);

    aumentar_pc();
}

void sum(char* registro_destino, char* registro_origen) {
    log_info(logger, "## PID: %d - Ejecutando: %s - %s %s", pcb_actual->pid, "SUM", registro_destino, registro_origen);
    uint32_t valor_destino = leer_registro(registro_destino);
    uint32_t valor_origen = leer_registro(registro_origen);

    uint32_t resultado = valor_destino + valor_origen;

    escribir_registro(registro_destino, resultado);

    log_info(logger, "Ejecutado SUM: guardado %s + %s (%d) en %s", registro_destino, registro_origen, resultado, registro_destino);
    if(!strcmp(registro_destino, "PC")==0) {
        aumentar_pc();
    }
}

void sub(char* registro_destino, char* registro_origen) {
    log_info(logger, "## PID: %d - Ejecutando: %s - %s %s", pcb_actual->pid, "SUB", registro_destino, registro_origen);
    uint32_t valor_destino = leer_registro(registro_destino);
    uint32_t valor_origen = leer_registro(registro_origen);

    uint32_t resultado = valor_destino - valor_origen;

    escribir_registro(registro_destino, resultado);

    log_info(logger, "Ejecutado SUB: guardado %s - %s (%d) en %s", registro_destino, registro_origen, resultado, registro_destino);
    if(!strcmp(registro_destino, "PC")==0) {
        aumentar_pc();
    }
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
}

void copy_mem(char* registro_tamanio, bool requiere_traduccion) {
    // 1. El tamaño a copiar es el valor GUARDADO adentro del registro
    uint32_t bytes_a_copiar = leer_valor_registro(registro_tamanio);
    
    uint32_t dir_logica_origen = pcb_actual->registros.si;
    uint32_t dir_logica_destino = pcb_actual->registros.di;
    
    uint32_t dir_fisica_origen = 0;
    uint32_t dir_fisica_destino = 0;

    // 2. Doble Traducción (MMU)
    if (requiere_traduccion) {
        int resultado_origen = obtener_direccion_fisica(dir_logica_origen, bytes_a_copiar);
        if (resultado_origen == -1) return; // SEG FAULT en Lectura
        dir_fisica_origen = (uint32_t)resultado_origen;

        int resultado_destino = obtener_direccion_fisica(dir_logica_destino, bytes_a_copiar);
        if (resultado_destino == -1) return; // SEG FAULT en Escritura
        dir_fisica_destino = (uint32_t)resultado_destino;
    } else {
        dir_fisica_origen = dir_logica_origen;
        dir_fisica_destino = dir_logica_destino;
    }

    // 3. LA OPERACIÓN (Lectura y Escritura consolidadas)
    // Traemos los datos desde el origen...
    void* datos_temporales = leer_memoria_consolidada(dir_fisica_origen, bytes_a_copiar);
    
    if (datos_temporales != NULL) {
        // ...y los mandamos a escribir al destino
        escribir_memoria_consolidada(dir_fisica_destino, datos_temporales, bytes_a_copiar);
        
        // Limpiamos el transporte
        free(datos_temporales);
        
        log_info(logger, "COPY_MEM exitoso. %d bytes copiados de %d a %d", 
                 bytes_a_copiar, dir_fisica_origen, dir_fisica_destino);
    }

    aumentar_pc();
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
    agregar_a_paquete(paquete, &entero_a_enviar, sizeof(int));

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

    // 2. Armamos el paquete
    t_paquete* paquete = crear_paquete(SYSCALL); // [codOp]

    t_syscalls codigo_syscall = in_out;
    agregar_a_paquete(paquete, &codigo_syscall, sizeof(t_syscalls)); // [Syscall]

    // [Datos_necesarios] -> Siempre conviene mandar el PID primero
    agregar_a_paquete(paquete, &(pcb_actual->pid), sizeof(uint32_t));
    agregar_a_paquete(paquete, &dir_logica, sizeof(uint32_t));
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
    agregar_a_paquete(paquete, &id_segmento, sizeof(int));
    agregar_a_paquete(paquete, &tamanio, sizeof(int));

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
    t_paquete* paquete = crear_paquete(SYSCALL);

    t_syscalls codigo_syscall = INIT_PROC;
    agregar_a_paquete(paquete, &codigo_syscall, sizeof(t_syscalls));

    // =========================================================
    // ¡EL PID VUELVE ACÁ!
    // Porque handle_syscall lo extrae globalmente antes del switch
    // =========================================================
    agregar_a_paquete(paquete, &(pcb_actual->pid), sizeof(uint32_t));

    // 3. Empaquetamos el string
    int longitud_nombre = strlen(archivo_instrucciones);
    agregar_a_paquete(paquete, &longitud_nombre, sizeof(int));
    agregar_a_paquete(paquete, archivo_instrucciones, longitud_nombre);
    
    // 4. Empaquetamos la prioridad al final
    agregar_a_paquete(paquete, &prioridad, sizeof(int));

    // 5. Enviamos
    enviar_paquete(paquete, fd_kernel_scheduler);
    eliminar_paquete(paquete);
    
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