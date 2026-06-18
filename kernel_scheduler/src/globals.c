#include "globals.h"

char** queues_algorithms = NULL;
int cantidad_colas = 0;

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
    }
    
    if (algoritmo_actual == MULTINIVEL)
    {
        queues_algorithms=config_get_array_value(config,"QUEUES_ALGORITHMS");
        
        while(queues_algorithms[cantidad_colas] != NULL){
            cantidad_colas++;
        }
    }
}  
