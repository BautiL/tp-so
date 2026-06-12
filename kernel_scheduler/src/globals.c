#include "globals.h"


void cargar_variables(t_config* config){
    char* algoritmo = config_get_string_value(config, "PLANIFICATION_ALGORITHM");
   
    if(strcmp(algoritmo, "FIFO") == 0){
        algoritmo_actual = FIFO;
    }
    else if(strcmp(algoritmo, "RR") == 0){
        algoritmo_actual = RR;
        quantum = config_get_int_value(config, "RR_QUANTUM");
    }
    else if(strcmp(algoritmo, "CMN") == 0){
        algoritmo_actual = MULTINIVEL;
    }
    else{
        log_error(logger,"Algoritmo invalido: %s",algoritmo);
        abort();
    }
}  
