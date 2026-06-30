#include "globals.h"

char** queues_algorithms = NULL;
int cantidad_colas = 0;
bool queue_preemption = false;
int timeout = 0;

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
        char* preemption_str = config_get_string_value(config, "QUEUE_PREEMPTION");
        if(preemption_str != NULL && strcmp(preemption_str, "TRUE") == 0){
            queue_preemption = true;
        } else {
            queue_preemption = false;
        }

    }

    timeout = config_get_int_value(config, "SUSPENSION_TIMEOUT");
}  

t_cpu* buscar_cpu_por_pid(int pid){

    pthread_mutex_lock(&mutex_cpus);
    for(int i = 0; i < list_size(lista_cpus); i++){

        t_cpu* cpu = list_get(lista_cpus,i);

        if(cpu != NULL && cpu->pid_ejecutando == pid){
            pthread_mutex_unlock(&mutex_cpus);
            return cpu;
        }
    }
    pthread_mutex_unlock(&mutex_cpus);
    return NULL;
}

bool existe_cpu_libre(){

    bool libre = false;
    pthread_mutex_lock(&mutex_cpus);
    for(int i = 0; i < list_size(lista_cpus); i++){
        t_cpu* cpu = list_get(lista_cpus,i);
        if(cpu != NULL && cpu->libre){
            libre = true;
            break;
        }
    }
    pthread_mutex_unlock(&mutex_cpus);
    return libre;
}

void enviar_interrupcion(t_cpu* cpu, int pid,op_code code) {
    t_paquete* paquete = crear_paquete(code);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    enviar_paquete(paquete, cpu->socket);
    eliminar_paquete(paquete);
}
