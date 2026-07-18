#include <utils/hello.h>
#include "conexion/conexion.h"
#include "conexion/manager_cpu.h"
#include "conexion/manager_io.h"
#include "planificacion/planificador.h"
#include "proceso/estados.h"
#include "planificacion/kernel_mutex.h"
#include "globals.h"

t_log* logger = NULL;
bool bsod_activado = false;
t_algoritmo_planificacion algoritmo_actual;
int quantum = 0;

int main(int argc, char* argv[]) {
    saludar("kernel_scheduler");    
//inicializacion  

    t_config* config = iniciar_config(argv[1]);
    
    logger = iniciar_logger();

    cargar_variables(config);

    conectarse_a_KernelMemory(config);

    //estados y semaforos  
    inicializar_Estados_y_Semaforos();
    inicializar_mutex_kernel();
    //lista de io
    inicializar_io();
    inicializar_cpu();
    inicializar_listas_y_semaforos_auxiliares_de_conexion();

//PLANIFICACION

    //inicializar planificador
    inicializarPlanificadorLargoPlazo();
    inicializarPlanificadorMedianoPlazo();
    inicializarPlanificadorCortoPlazo();
    //Inicializar gestion de bloqueados
    inicializarGestionDeBlockeadosPorIO();

    //crear proceso inicial
    char* path_inicial = argv[2];
    crear_proceso_inicial(path_inicial);

//SERVIDOR Y SERVICIOS
    iniciar_servidor_Kernel(config);
    
    limpiar_recursos(config);

    return 0;
}