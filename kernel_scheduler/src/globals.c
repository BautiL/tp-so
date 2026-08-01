#include "globals.h"

char** queues_algorithms = NULL;
int cantidad_colas = 0;
bool queue_preemption = false;
int timeout = 0;
bool compactacion_activada = false;
bool confirmacion_compactacion_enviada = false;
sem_t sem_fin_compactacion;

pthread_mutex_t mutex_compactacion = PTHREAD_MUTEX_INITIALIZER;
int syscalls_no_bloqueantes_en_curso = 0;
int pid_esperando_compactacion = -1;
bool desalojos_enviados = false;
pthread_mutex_t mutex_bsod = PTHREAD_MUTEX_INITIALIZER;

t_list* pids_fallidos_esta_ronda = NULL;
pthread_mutex_t mutex_pids_fallidos = PTHREAD_MUTEX_INITIALIZER;

t_list* mem_allocs_holdeados = NULL;
pthread_mutex_t mutex_mem_allocs_holdeados = PTHREAD_MUTEX_INITIALIZER;

pthread_cond_t cond_compactacion_finalizada = PTHREAD_COND_INITIALIZER;

t_algoritmo_planificacion string_a_algoritmo(char* algoritmo){

    if(strcmp(algoritmo, "FIFO") == 0){
        return FIFO;
    }

    if(strcmp(algoritmo, "RR") == 0){
        return RR;
    }

    if(strcmp(algoritmo, "CMN") == 0){
        return MULTINIVEL;
    }

    log_error(logger,"Algoritmo invalido: %s",algoritmo);

    abort();
}

void cargar_variables(t_config* config){
    char* algoritmo = config_get_string_value(config, "PLANIFICATION_ALGORITHM");
     algoritmo_actual =
        string_a_algoritmo(algoritmo);

      if(algoritmo_actual == RR){
        quantum =
            config_get_int_value(config,"RR_QUANTUM");
            log_info(logger, "Valor de quantum : %d", quantum);
    }
    
    if (algoritmo_actual == MULTINIVEL)
    {
        quantum = config_get_int_value(config,"RR_QUANTUM");
        log_info(logger, "Valor de quantum : %d", quantum);
    }
    
    
    if (algoritmo_actual == MULTINIVEL)
    {
        queues_algorithms=config_get_array_value(config,"QUEUES_ALGORITHMS");
        
        while(queues_algorithms[cantidad_colas] != NULL){
            cantidad_colas++;
        }
        char* preemption_str = config_get_string_value(config, "QUEUE_PREEMPTION");
        if(preemption_str != NULL && strcmp(preemption_str, "TRUE") == 0){
            queue_preemption = true;
        } else {
            queue_preemption = false;
        }

    }

    timeout = config_get_int_value(config, "SUSPENSION_TIMEOUT");
}  

void activar_compactacion(){
    pthread_mutex_lock(&mutex_compactacion);
    compactacion_activada = true;
    pthread_mutex_unlock(&mutex_compactacion);
}

void desactivar_compactacion(){
    pthread_mutex_lock(&mutex_compactacion);
    compactacion_activada = false;
    pthread_mutex_unlock(&mutex_compactacion);
}
