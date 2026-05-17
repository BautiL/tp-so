#include <utils/hello.h>
#include "Kernel_Conexion.h"
#include "planificador.h"

int main(int argc, char* argv[]) {
    saludar("kernel_scheduler");    
    //Inicializar config
    t_config* config = iniciar_config(argv[1]);
    inicializar_io_lists();

    //Inicializar logger
    t_log * logger = iniciar_logger();

    //Establecer conexion con kernel memory
    conectarse_a_KernelMemory(config, logger);

    inicializar_planificador(logger);

    // 👇 crear proceso inicial
    char* path_inicial = argv[2];
    crear_proceso_inicial(path_inicial);

    // 👇 iniciar scheduler
    iniciar_planificador();

    //Aca va a haber que resolver lo que haya que resolver
    //Porque una vez que inicie el servidor se queda en escucha
    //Sino se puede hacer un hilo para levantar el servidor, pero no esta hecho asi 

    //Inicia el servidor y se queda esperando y recibiendo clientes en multihilo
    iniciar_servidor_Kernel(config, logger);
    
    limpiar_recursos(config,logger);

    return 0;
}