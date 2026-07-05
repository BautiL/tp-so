#include "manager_cpu.h"

t_list* lista_cpus = NULL;
pthread_mutex_t mutex_cpus = PTHREAD_MUTEX_INITIALIZER;
sem_t cpus_libres;

pthread_mutex_t mutex_cantidad_total_cpus = PTHREAD_MUTEX_INITIALIZER;
int cantidad_total_cpus = 0;

void inicializar_cpu(){
    lista_cpus = list_create();
    sem_init(&cpus_libres, 0, 0);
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

void eliminar_cpu(t_cpu* cpu){
    pthread_mutex_lock(&mutex_cpus);
    bool removida = list_remove_element(lista_cpus,cpu);
    pthread_mutex_unlock(&mutex_cpus);

    pthread_mutex_lock(&mutex_cantidad_total_cpus);
    cantidad_total_cpus--;
    pthread_mutex_unlock(&mutex_cantidad_total_cpus);

    if(removida){
        close(cpu->socket);
        free(cpu);
    }
}

void liberar_cpu(int socket_cpu) {
    bool cpu_encontrada = false;

    pthread_mutex_lock(&mutex_cpus);

    for (int i = 0; i < list_size(lista_cpus); i++) {
        t_cpu* cpu = list_get(lista_cpus, i);

        if (cpu != NULL && cpu->socket == socket_cpu) {
            cpu->libre = true;
            cpu->pid_ejecutando = -1;
            cpu_encontrada = true;
            break;
        }
    }

    pthread_mutex_unlock(&mutex_cpus);

    if (cpu_encontrada) {
        sem_post(&cpus_libres);
    }
}

bool cpu_esta_libre(void* ptr){
    t_cpu* cpu = ptr;
    return cpu->libre;
}

t_cpu* obtener_cpu_libre(){
    t_cpu* cpu = NULL;

    pthread_mutex_lock(&mutex_cpus);

    cpu = list_find(lista_cpus, cpu_esta_libre);

    if(cpu != NULL){
        cpu->libre = false;
    }

    pthread_mutex_unlock(&mutex_cpus);

    return cpu;
}

t_cpu* buscar_cpu_por_socket(int socket_cpu){
    pthread_mutex_lock(&mutex_cpus);
    for(int i= 0 ; i < list_size(lista_cpus); i++){
        t_cpu* cpu = list_get(lista_cpus, i);

        if (cpu != NULL && cpu->socket == socket_cpu)
        {
            pthread_mutex_unlock(&mutex_cpus);
            return cpu;
        }
    }
    pthread_mutex_unlock(&mutex_cpus);
    return NULL;
}