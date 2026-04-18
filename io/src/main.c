#include <utils/hello.h>
#include "Io_Conexion.h"

int main(int argc, char* argv[]) {
    saludar("io");

    if (argc != 3)
    {
        fprintf(stderr, "Error de ejecucion, Uso correcto: %s <config_path> <otro_param>\n", argv[0]);
        exit(EXIT_FAILURE);
    }
    
    char* pathconfig = argv[1];

   // 1. Inicializar config
    t_config* config = iniciar_config(pathconfig);

    //Me traigo el lelvel desde config
    t_log_level level = log_level_from_string(config_get_string_value(config, "LOG_LEVEL"));

    // 2. Inicializar logger
    t_log* logger = iniciar_logger(level);

    // 3. Conectarse al Kernel (incluye handshake), se guarda en la variable -> int conexion_kernel = -1;
    conectarse_a_KernelScheduler(config, logger);

    //4.Cerrar todo
    limpiar_recursos(config, logger);

    return 0;
}