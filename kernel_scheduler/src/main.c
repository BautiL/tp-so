#include <utils/hello.h>
#include "Kernel_Conexion.h"
#include "planificador.h"
#include "globals.h"
#include "estados.h"

t_log* logger = NULL;
bool bsod_activado = false;
t_algoritmo_planificacion algoritmo_actual;
int quantum = 0;

int main(int argc, char* argv[]) {
    saludar("kernel_scheduler");    
//=============PARTE DE INICIALIZACION INICIAL============   
    //Inicializar config
    t_config* config = iniciar_config(argv[1]);
    
    //Inicializar logger
    logger = iniciar_logger();

    cargar_variables(config);

    //Establecer conexion con kernel memory
    conectarse_a_KernelMemory(config);

    //inicializo los estados y semaforos  
    inicializar_Estados_y_Semaforos();

    //inicializar planificador
    inicializarPlanificadorLargoPlazo();
    inicializarPlanificadorCortoPlazo();

    //crear proceso inicial
    char* path_inicial = argv[2];
    crear_proceso_inicial(path_inicial);

    
//=============PARTE PLANIFICACION=================
    //iniciar scheduler
 
    
    //Inicializa la lista de io , para guardar todas las instancias
    inicializar_io_y_cpu_lists();
    //Inicializar gestion de bloqueados
    inicializarGestionDeBlockeadosPorIO();
    
//============PARTE SERVIDOR Y SERVICIOS===========
    //Inicia el servidor y se queda esperando y recibiendo clientes en multihilo
    iniciar_servidor_Kernel(config);
    
    limpiar_recursos(config);

    return 0;
}

//EJEMPLO PARA PROBAR LA GESTION DEL ESTADO BLOQUEADO PARA IO 
/*
#include <utils/hello.h>

#include "Kernel_Conexion.h"
#include "planificador.h"
#include "logger.h"
#include "estados.h"

t_log* logger = NULL;

int main(int argc, char* argv[]) {

    saludar("kernel_scheduler_test");

    //========================================================
    // LOGGER
    //========================================================

    logger = iniciar_logger();

    //========================================================
    // ESTADOS Y SEMAFOROS
    //========================================================

    inicializar_Estados_y_Semaforos();

    //========================================================
    // LISTAS IO
    //========================================================

    inicializar_io_lists();

    //========================================================
    // LISTA PCB EN IO
    //========================================================

    lista_de_pcbs_en_io = list_create();

    //========================================================
    // HILO BLOCK
    //========================================================

    inicializarGestionDeBlockeadosPorIO();

    //========================================================
    // PCB TEST
    //========================================================

    t_pcb* pcb = crear_pcb(1, 0);

    log_info(logger, "PCB creado PID=%d", pcb->pid);

    //========================================================
    // NEW
    //========================================================

    agregar_a_new(pcb);

    log_info(logger, "PID %d agregado a NEW", pcb->pid);

    sleep(1);

    //========================================================
    // READY
    //========================================================

    mover_new_a_ready(pcb);

    log_info(logger, "PID %d movido a READY", pcb->pid);

    sleep(1);

    //========================================================
    // CONFIG IO
    //========================================================

    pcb->tipo = IO_SLEEP;

    pcb->milisegundos = 5000;

    //========================================================
    // BLOCK
    //========================================================

    mover_ready_a_exec(pcb);

    mover_exec_a_block(pcb);

    log_info(logger,
             "PID %d movido a BLOCK con IO_SLEEP",
             pcb->pid);

    //========================================================
    // INICIAR SERVIDOR
    //========================================================

    t_config* config = iniciar_config(argv[1]);

    iniciar_servidor_Kernel(config);

    return 0;
}
*/