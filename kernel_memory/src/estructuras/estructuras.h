#ifndef ESTRUCTURAS
#define ESTRUCTURAS

#include <commons/collections/dictionary.h>
#include <commons/collections/list.h>
#include <semaphore.h>
#include <commons/bitarray.h>

typedef struct {
    t_dictionary* procesos;
    t_list* bloques_memoria;
    t_list* memory_sticks;
    int tamanio_total;

    t_dictionary* lecturas_pendientes;
    int fd_scheduler;
} t_kernel_memory;

typedef struct {
    uint32_t tamanio_total_swap;
    uint32_t tamanio_bloque_swap;
    uint32_t cantidad_bloques;
    t_bitarray* bitmap_swap;
} t_swap;

typedef struct {
    char* log_level;
    int segment_max_size;
    char* allocation_strategy;
    int instruction_delay;
    int compaction_delay;
    char* scripts_basepath;
} t_kernel_memory_config;

typedef struct {
    uint32_t pid;
    void* buffer;
    uint32_t bytes_totales;
    uint32_t bytes_recibidos;
    sem_t sem_fin;
    pthread_mutex_t mutex;
} t_lectura_pendiente;

/*
typedef struct {
    uint32_t pid;
    char* path;
    t_list* instrucciones;
    t_contexto* contexto;

    bool suspendido;
} t_proceso;

typedef struct {
    uint32_t pc;
    uint32_t ax;
    uint32_t bx;
    uint32_t cx;
    uint32_t dx;
    uint32_t eax;
    uint32_t ebx;
    uint32_t ecx;
    uint32_t edx;
    uint32_t si;
    uint32_t di;

    t_list* segmentos;
} t_contexto;
*/

typedef struct {
    uint32_t sid;
    uint32_t pid;
    uint32_t base;
    uint32_t tamanio;

    bool suspendido;
    uint32_t cantidad_bloques_swap;
    uint32_t* bloques_swap;
} t_segmento;

typedef struct {
    bool libre;
    uint32_t base;
    uint32_t tamanio;
    uint32_t pid;
    uint32_t sid;
} t_bloque_memoria;

/*
typedef struct {
    uint32_t base;
    uint32_t limite;
    uint32_t tamanio;
} t_memory_stick;
*/

extern t_kernel_memory* memoria;
extern t_kernel_memory_config* memoria_config;
extern t_swap* swap;
extern sem_t sem_escritura_ms;

void inicializar_estructuras_memoria(t_config* archivo_config);
void destruir_estructuras_memoria();
void fusionar_bloques_libres(int indice);
void marcar_bloque_libre(uint32_t pid, uint32_t sid);

#endif