#include <utils/hello.h>
#include <stdlib.h>
#include <stdio.h>
#include <commons/log.h>
#include <commons/config.h>
#include <utils/utils.h>

// FDs de servidores
int fd_kernel_scheduler = -1;
int fd_kernel_memory = -1;
int fd_memory_stick = -1;

void conectarse_a_servidores(t_config* config, t_log* logger) {
    op_code cpu_id = HANDSHAKE_CPU;
    // 1. Conexión a Kernel Memory
    char* ip_memoria = config_get_string_value(config, "IP_KERNEL_MEMORY");
    char* puerto_memoria = config_get_string_value(config, "PUERTO_KERNEL_MEMORY");
    fd_kernel_memory = crear_conexion(ip_memoria, puerto_memoria);
    
    
    if (fd_kernel_memory != -1) {
        log_info(logger, "Conectado a Kernel Memory (FD: %d)", fd_kernel_memory);
        send(fd_kernel_memory, &cpu_id, sizeof(op_code), 0);
    }

    // 2. Conexión a Kernel Scheduler
    char* ip_kernel = config_get_string_value(config, "IP_KERNEL_SCHEDULER");
    char* puerto_kernel = config_get_string_value(config, "PUERTO_KERNEL_SCHEDULER");
    fd_kernel_scheduler = crear_conexion(ip_kernel, puerto_kernel);
    
    if (fd_kernel_scheduler != -1) {
        log_info(logger, "Conectado a Kernel Scheduler (FD: %d)", fd_kernel_scheduler);
        send(fd_kernel_scheduler, &cpu_id, sizeof(op_code), 0);
    }

    // 3. Conexión a Memory Stick
    char* ip_stick = config_get_string_value(config, "IP_STICK");
    char* puerto_stick = config_get_string_value(config, "PUERTO_STICK");
    fd_memory_stick = crear_conexion(ip_stick, puerto_stick);
    
    if (fd_memory_stick != -1) {
        log_info(logger, "Conectado a Memory Stick (FD: %d)", fd_memory_stick);
        send(fd_memory_stick, &cpu_id, sizeof(op_code), 0);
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

int main(int argc, char* argv[]) {
    saludar("cpu");

    // 1. Crear el Logger
    t_log* logger = log_create("cpu.log", "CPU", 1, LOG_LEVEL_INFO);
    
    // 2. Crear el Config
    t_config* config = config_create("../src/cpu.config");

    if (config == NULL) {
        log_error(logger, "No se pudo leer el archivo de configuración");
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    // 3. conectar CPU a los servidores necesarios
    conectarse_a_servidores(config, logger);

    // 4. Iniciar el ciclo de Fetch-Decode-Execute
    // 1. MOCK DEL KERNEL: Creamos un PCB falso a mano
    pcb_actual = malloc(sizeof(t_pcb));
    pcb_actual->pid = 999;
    pcb_actual->registros.PC = 0;
    // Inicializamos registros en 0
    pcb_actual->registros.AX = 0;
    pcb_actual->registros.BX = 0;

    bool fin_de_proceso = false;

    while (!fin_de_proceso) {
        fetch();
    }

    // Al final, limpiar recursos
    limpiar_recursos(logger, config);


    return 0;
}
