#include <utils/hello.h>
#include <utils/utils.h>
#include "kernel_memory_conexion.h"
#include "cpu/cpu.h"
#include "logger/logger.h"
#include "estructuras/estructuras.h"

int main(int argc, char* argv[]) {

    t_config* archivo_config = config_create(argv[1]);

    if (archivo_config == NULL) {
        printf("No se pudo abrir el archivo de configuración\n");
        return EXIT_FAILURE;
    }

    saludar("kernel_memory");

    // 1. Inicialización
    iniciar_logger();
    inicializar_estructuras_memoria(archivo_config);
    t_config* config = config_create("src/kernel_memory.config");

    if (config == NULL) {
        log_error(logger, "Error al cargar configuración");
        return EXIT_FAILURE;
    }

    // 2. Levantar el servidor
    char* puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");
    int fd_servidor = iniciar_servidor("0.0.0.0", puerto_escucha);

    // 3. Pasar el control a nuestra nueva abstracción
    // (El programa se va a quedar bloqueado adentro de esta función)
    atender_conexiones_multihilo(fd_servidor);

    // 4. Limpieza (Si por algún motivo el loop se rompe y llega hasta acá)
    log_destroy(logger);
    destruir_estructuras_memoria();
    config_destroy(config);
    
    return EXIT_SUCCESS;
}
