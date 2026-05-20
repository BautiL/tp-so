#include <utils/hello.h>
#include "Kernel_Conexion.h"
#include "planificador.h"
#include "logger.h"

t_log* logger = NULL;

int main(int argc, char* argv[]) {
    saludar("kernel_scheduler");    
    
    //Inicializar config
    t_config* config = iniciar_config(argv[1]);
    //Inicializar logger
    logger = iniciar_logger();

    //Establecer conexion con kernel memory
    conectarse_a_KernelMemory(config);

    //inicializo los estados y semaforos  
    inicializar_Estados_y_Semaforos();

    //inicializar planificador
    inicializar_planificador();

    //crear proceso inicial
    char* path_inicial = argv[2];
    crear_proceso_inicial(path_inicial);

    //iniciar scheduler
    iniciar_planificador();

    //Inicializar gestion de bloqueados
    inicializarGestionDeBlockeados();
    
    //Inicializa la lista de io , para guardar todas las instancias
    inicializar_io_lists();
    
    //Inicia el servidor y se queda esperando y recibiendo clientes en multihilo
    iniciar_servidor_Kernel(config);
    
    limpiar_recursos(config);

    return 0;
}