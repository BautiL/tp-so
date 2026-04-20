#include <utils/hello.h>
#include "Swap_Conexion.h"

int main(int argc, char* argv[]) {
    saludar("swap");

    // 1. Inicializar config
    t_config* config = iniciar_config("s../src/swap.config");

    // 2. Inicializar logger
    t_log* logger = iniciar_logger();

    // 3. Conectarse al Kernel Memory (incluye handshake), se guarda en la variable -> int conexion_kernel = -1;
    conectarse_a_KernelMemory(config, logger);

    //4.Cerrar todo
    limpiar_recursos(config, logger);

    return 0;
}
