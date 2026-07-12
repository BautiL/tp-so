#ifndef MANAGER_CPU_H
#define MANAGER_CPU_H

#include <utils/utils.h>
#include<commons/collections/list.h>
#include <semaphore.h>
#include "./pcb.h"

typedef struct{
    int id_cpu;
    int socket;
    bool libre;
    int pid_ejecutando;
    int rafaga_id;
    bool esperando_syscall_no_bloqueante;
    int pid_de_la_syscall_no_bloqueante;
} t_cpu;

//listas de cpus
extern t_list* lista_cpus;
extern pthread_mutex_t mutex_cpus;
extern sem_t cpus_libres;

extern pthread_mutex_t mutex_cantidad_total_cpus;
extern int cantidad_total_cpus;

void inicializar_cpu();

t_cpu* buscar_cpu_por_pid(int pid);
bool existe_cpu_libre();
void enviar_interrupcion(t_cpu* cpu, int pid,op_code code);
void eliminar_cpu(t_cpu* cpu);
void liberar_cpu(int socket_cpu);
bool cpu_esta_libre(void* ptr);
bool todas_cpus_libres();
void frenar_y_desalojar_cpus();

t_cpu* buscar_cpu_reservada_para_pid(int pid);
void reservar_cpu_para_syscall_larga(t_cpu* cpu, int pid);
void reanudar_en_cpu_reservada(t_cpu* cpu, t_pcb* pcb);

t_cpu* obtener_cpu_libre();
t_cpu* buscar_cpu_por_socket(int socket_cpu);

#endif