#include <utils/hello.h>
#include <stdlib.h>
#include <stdio.h>
#include <commons/log.h>
#include <commons/config.h>
#include <commons/collections/list.h>
#include <utils/utils.h>
#include "fetch/fetch.h"
#include "check_interrupt/check.h"
#include "instrucciones/instrucciones.h"
#include "cpu.h"

t_log* logger = NULL;
char* id = NULL;
char* config_name = NULL;
// FDs de servidores
int fd_kernel_scheduler = -1;
int fd_kernel_memory = -1;
int fd_memory_stick = -1;

uint32_t tam_max_segmento = 0;
t_pcb* pcb_actual = NULL;

void conectarse_a_servidores(t_config* config, t_log* logger, int identificador_real) {
    op_code cpu_id = HANDSHAKE_CPU;
    // 1. Conexión a Kernel Memory
    char* ip_memoria = config_get_string_value(config, "IP_ESCUCHA_KERNEL_MEMORY");
    char* puerto_memoria = config_get_string_value(config, "PUERTO_ESCUCHA_KERNEL_MEMORY");
    fd_kernel_memory = crear_conexion(ip_memoria, puerto_memoria);
    
    
    if (fd_kernel_memory != -1) {
        log_info(logger, "Conectado a Kernel Memory (FD: %d)", fd_kernel_memory);
        send(fd_kernel_memory, &cpu_id, sizeof(op_code), 0);
        recv(fd_kernel_memory, &tam_max_segmento, sizeof(uint32_t), MSG_WAITALL);
    }

    // 2. Conexión a Kernel Scheduler
    char* ip_kernel = config_get_string_value(config, "IP_ESCUCHA_KERNEL_SCHEDULER");
    char* puerto_kernel = config_get_string_value(config, "PUERTO_ESCUCHA_KERNEL_SCHEDULER");
    fd_kernel_scheduler = crear_conexion(ip_kernel, puerto_kernel);
    
    if (fd_kernel_scheduler != -1) {
        log_info(logger, "Conectado a Kernel Scheduler (FD: %d)", fd_kernel_scheduler);

        send(fd_kernel_scheduler, &cpu_id, sizeof(op_code), 0);
        
        send(fd_kernel_scheduler, &identificador_real, sizeof(int), 0);
        
        // 3. Esperamos el OK del Scheduler para no desalinear los sockets
        int respuesta_scheduler;
        recv(fd_kernel_scheduler, &respuesta_scheduler, sizeof(int), MSG_WAITALL);
        
        if (respuesta_scheduler == 1) {
            log_info(logger, "Handshake con Scheduler completado exitosamente.");
        }
    }

    // 3. Conexión a Memory Stick
    char* ip_stick = config_get_string_value(config, "IP_ESCUCHA_MEMORY_STICK_1");
    char* puerto_stick = config_get_string_value(config, "PUERTO_ESCUCHA_MEMORY_STICK_1");
    fd_memory_stick = crear_conexion(ip_stick, puerto_stick);
    
    if (fd_memory_stick != -1) {
        log_info(logger, "Conectado a Memory Stick (FD: %d)", fd_memory_stick);
        send(fd_memory_stick, &cpu_id, sizeof(op_code), 0);
        op_code rta_hs = recibir_operacion(fd_memory_stick);
        if (rta_hs != HANDSHAKE_OK) {
            log_warning(logger, "El Memory Stick no respondió el handshake correctamente.");
        }
    }
}

void limpiar_recursos(t_log* logger, t_config* config) {
    if (logger != NULL) {
        log_destroy(logger);
    }
    if (config != NULL) {
        config_destroy(config);
    }
    // Cerrar conexiones si están abiertas
    if (fd_kernel_memory != -1) {
        close(fd_kernel_memory);
    }
    if (fd_kernel_scheduler != -1) {
        close(fd_kernel_scheduler);
    }
    if (fd_memory_stick != -1) {
        close(fd_memory_stick);
    }
}

t_pcb* deserializar_pcb(t_buffer* buffer) {
    t_pcb* pcb = malloc(sizeof(t_pcb));

    // 1. Extraemos lo estático (PID y Registros)
    pcb->pid = extraer_uint32_del_buffer(buffer);
    pcb->registros.pc = extraer_uint32_del_buffer(buffer);
    pcb->registros.ax = extraer_uint32_del_buffer(buffer);
    pcb->registros.bx = extraer_uint32_del_buffer(buffer);
    pcb->registros.cx = extraer_uint32_del_buffer(buffer);
    pcb->registros.dx = extraer_uint32_del_buffer(buffer);
    pcb->registros.eax = extraer_uint32_del_buffer(buffer);
    pcb->registros.ebx = extraer_uint32_del_buffer(buffer);
    pcb->registros.ecx = extraer_uint32_del_buffer(buffer);
    pcb->registros.edx = extraer_uint32_del_buffer(buffer);
    pcb->registros.si = extraer_uint32_del_buffer(buffer);
    pcb->registros.di = extraer_uint32_del_buffer(buffer);

    // 2. Extraemos el tamaño de la lista
    uint32_t cantidad_segmentos = extraer_uint32_del_buffer(buffer);
    
    // 3. Inicializamos la lista vacía usando la función de las commons
    pcb->tabla_segmentos = list_create();

    // 4. Bucle dinámico: Damos tantas vueltas como segmentos haya
    for (int i = 0; i < cantidad_segmentos; i++) {
        
        // Reservamos memoria para un segmento nuevo
        t_segmento* nuevo_segmento = malloc(sizeof(t_segmento));
        
        // Extraemos sus 3 datos (OJO: tiene que ser en el mismo orden que los mandó Memoria)
        nuevo_segmento->id = extraer_uint32_del_buffer(buffer);
        nuevo_segmento->direccion_base = extraer_uint32_del_buffer(buffer);
        nuevo_segmento->tamanio = extraer_uint32_del_buffer(buffer);
        
        // Lo agregamos a la lista del pcb
        list_add(pcb->tabla_segmentos, nuevo_segmento);
    }

    return pcb;
}

int main(int argc, char* argv[]) {
    saludar("cpu");
    lista_sticks = list_create();
    config_name = argv[1];
    int id = atoi(argv[2]);
    // Asegurate de que logger sea global si lo usás en fetch.c
    logger = log_create("cpu.log", "CPU", 1, LOG_LEVEL_INFO);
    t_config* config = config_create(config_name);

    if (config == NULL) {
        log_error(logger, "No se pudo leer el archivo de configuración");
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    conectarse_a_servidores(config, logger, id);

    // ==============================================================
    // EL CICLO PRINCIPAL DE LA CPU
    // ==============================================================
while (1) {
    log_info(logger, "CPU ociosa. Esperando PID del Kernel Scheduler...");

    op_code operacion_kernel = recibir_operacion(fd_kernel_scheduler);

    if (operacion_kernel == EJECUTAR_PROCESO) {
        t_buffer* buffer_kernel = recibir_buffer(fd_kernel_scheduler);
        uint32_t pid_recibido = extraer_uint32_del_buffer(buffer_kernel);
        eliminar_buffer(buffer_kernel);
        log_info(logger, "Kernel despachó el PID: %d. Solicitando contexto...", pid_recibido);

        t_paquete* peticion_contexto = crear_paquete(SOLICITUD_CONTEXTO);
        agregar_a_paquete(peticion_contexto, &pid_recibido, sizeof(uint32_t));
        log_info(logger, "DEBUG RED: fd_kernel_scheduler vale %d y fd_kernel_memory vale %d", fd_kernel_scheduler, fd_kernel_memory);
        enviar_paquete(peticion_contexto, fd_kernel_memory);
        log_info(logger, "Enviada solicitud de contexto para PID: %d a Kernel Memory", pid_recibido);
        eliminar_paquete(peticion_contexto);

        op_code rta_memoria = recibir_operacion(fd_kernel_memory);
        log_info(logger, "DEBUG RED: Operación recibida de Kernel Memory: %d", rta_memoria);
        if (rta_memoria == CONTEXTO_EJECUCION) {
            t_buffer* buffer_memoria = recibir_buffer(fd_kernel_memory);
            pcb_actual = deserializar_pcb(buffer_memoria);
            eliminar_buffer(buffer_memoria);

            bool fin_de_proceso = false;

            while (!fin_de_proceso) {
                fetch();
                if (desalojo_por_syscall || desalojo_por_error || check_interrupt()) {
                    fin_de_proceso = true;
                    desalojo_por_syscall = false;
                    desalojo_por_error = false;
                }
            }

            log_info(logger, "Desalojando PID: %d", pcb_actual->pid);
            if (pcb_actual->tabla_segmentos != NULL) {
                list_destroy_and_destroy_elements(pcb_actual->tabla_segmentos, free);
            }

            free(pcb_actual);
            pcb_actual = NULL;
        }

    } else if (operacion_kernel == INTERRUPCION_FIN_DE_QUANTUM ||
               operacion_kernel == INTERRUPCION_DESALOJO_POR_PRIORIDAD ||
               operacion_kernel == INTERRUPCION_DESALOJO_POR_COMPACTACION) {
        // CPU ya estaba ociosa, la interrupción llegó tarde (race condition normal)
        // HAY QUE leer el buffer igual para no corromper el socket
        t_buffer* buffer = recibir_buffer(fd_kernel_scheduler);
        uint32_t pid_interrumpido = extraer_uint32_del_buffer(buffer);
        eliminar_buffer(buffer);
        log_warning(logger, "Interrupción (op=%d, PID=%d) llegó con CPU ociosa. Descartada.",operacion_kernel, pid_interrumpido);

    } else {
        log_error(logger, "Se desconectó el Kernel o mandó un código inválido.");
        break;
    }
}

    limpiar_recursos(logger, config);
    return 0;
}
