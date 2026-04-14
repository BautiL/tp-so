#include <utils/hello.h>
#include "Io_Conexion.h"

int main(int argc, char* argv[]) {
    saludar("io");

    // 1. Inicializar config
    t_config* config = iniciar_config("src/Io.config");

    // 2. Inicializar logger
    t_log* logger = iniciar_logger();

    // 3. Conectarse al Kernel (incluye handshake), se guarda en la variable -> int conexion_kernel = -1;
    conectarse_a_KernelScheduler(config, logger);

    //4.Cerrar todo
    limpiar_recursos(config, logger);

    return 0;
}