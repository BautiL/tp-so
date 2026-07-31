#ifndef UTILS_H_
#define UTILS_H_

#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>
#include <netdb.h>
#include <commons/log.h>
#include <string.h>
#include <sys/select.h>
#include <pthread.h>
#include <commons/config.h>
typedef enum {
    //HANDSHAKES
    HANDSHAKE_CPU = 1,
    HANDSHAKE_KERNEL_SCHEDULER = 2,
    HANDSHAKE_KERNEL_MEMORY = 3,
    HANDSHAKE_MEMORY_STICK = 4,
    HANDSHAKE_IO = 5,
    HANDSHAKE_SWAP = 6,
    HANDSHAKE_OK = 7,

   // Memory
    LECTURA_MEMORIA = 8,
    LECTURA_OK = 9,
    ESCRITURA_MEMORIA = 10,
    ESCRITURA_OK = 11,

    //IO
    EJECUTAR_IO = 12,
    IO_FINALIZO = 13,
    
    //Kernel_Scheduler
    MEMORIA_CORRUPTA = 14,
    EJECUTAR_PROCESO = 15,
    SOLICITUD = 16,
    
    //interrupciones
    INTERRUPCION_FIN_DE_QUANTUM = 17,
    INTERRUPCION_DESALOJO_POR_PRIORIDAD = 18,
    INTERRUPCION_DESALOJO_POR_COMPACTACION = 19,
    DESALOJO_POR_SEG_FAULT = 20,
    
    
    //Syscall
    SYSCALL = 21, // El paquete de la syscal debe ser [codOp][Syscall][Datos_necesarios]
    
    //Respuesta Interrupcion
    PROCESO_DESALOJADO = 22, 

    //para/de kernelMemory
    SOLICITUD_INSTRUCCION = 23,
    ACTUALIZAR_CONTEXTO = 24,
    CONTEXTO_ACTUALIZADO_OK = 25,
    CONTEXTO_EJECUCION = 26,
    CREAR_PROCESO = 27,
    PROCESO_CREADO_OK = 28,
    FINALIZAR_PROCESO = 29,
    CREAR_SEGMENTO = 30,
    ELIMINAR_SEGMENTO = 31,
    SUSPENDER_PROCESO = 32,
    MEMORIA_DISPONIBLE = 33,
    DES_SUSPENDER_PROCESO = 34,
    DESUSPENSION_OK = 35,
    DESUSPENSION_NO = 36,
    CONSULTA_STICK_POR_DIRECCION = 37,
    RESPUESTA_STICK_INFO = 38,
    COMPACTACION = 39,
    LISTO_PARA_COMPACTAR= 40,
    COMPACTACION_FINALIZADA = 41,

    //SWAP
    LECTURA_SWAP = 42,
    LECTURA_SWAP_OK = 43,
    ESCRITURA_SWAP = 44,
    ESCRITURA_SWAP_OK = 45,

    DESALOJO_ERROR_FISICO = 46,
    SOLICITUD_CONTEXTO = 47,
    INFO_SWAP = 48,

    TAMANIO_STICK=49,

    CREACION_OK=50,
    CREACION_NO=51,
    ERROR_DIRECCION_INVALIDA=52,
    ESCRITURA_NO=53,
    LECTURA_NO=54,
    SEGMENTO_ELIMINADO=55,
    SUSPENSION_OK=56,
    SUSPENSION_NO=57
} op_code;

typedef enum{
    DESALOJO_POR_FIN_DE_QUANTUM = 1,
    DESALOJO_POR_PRIORIDAD = 2,
    DESALOJO_POR_COMPACTACION = 3
} t_motivo_desalojo;
typedef enum{
    MUTEX_CREATE = 1,
    MUTEX_LOCK = 2,
    MUTEX_UNLOCK = 3,
    MEM_ALLOC = 4,
    MEM_FREE = 5,
    SLEEP = 6,
    STDOUT = 7,
    STDIN = 8,
    INIT_PROC = 9,
    EXIT = 10
} t_syscalls;

typedef struct {
    uint32_t size; // Tamaño del contenido
    uint32_t offset; // Posición de lectura/escritura
    void* stream; // Los bytes mágicos
} t_buffer;

typedef struct {
    op_code codigo_operacion;
    t_buffer* buffer;
} t_paquete;

typedef enum {
    IO_STDIN = 1,
    IO_STDOUT = 2,
    IO_SLEEP = 3,
    IO_NINGUNA=4
} tipo_io;

typedef struct {
    int id;              // Para los logs (Stick 0, Stick 1...)
    int socket_fd;       // El FD específico para mandarle mensajes a ESTE stick
    uint32_t base;       // Dirección física donde arranca (Ej: 0)
    uint32_t limite;     // Dirección física donde termina (Ej: 64)
    uint32_t tamanio;
    char* ip;
    char* puerto;
} t_info_stick;

/**
 * @name iniciar_servidor
 * @brief Inicia un servidor escuchando en una IP y puerto específicos.
 * @param ip Dirección IP (ej: "127.0.0.1")
 * @param puerto Puerto a escuchar (ej: "8000")
 * @return File Descriptor del socket servidor, o -1 en caso de error.
 */
int iniciar_servidor(char* ip, char* puerto);

/**
 * @name esperar_cliente
 * @brief Se bloquea esperando que un cliente se conecte al servidor.
 * @param socket_servidor El FD del servidor que está escuchando.
 * @return File Descriptor del socket cliente conectado.
 */
int esperar_cliente(int socket_servidor);

/**
 * @name crear_conexion
 * @brief Conecta un cliente a un servidor específico.
 * @param ip Dirección IP del servidor.
 * @param puerto Puerto del servidor.
 * @return File Descriptor de la conexión, o -1 en caso de error.
 */
int crear_conexion(char *ip, char* puerto);

/**
 * @name iniciar_multiplexacion
 * @brief Inicia un bucle select() para atender múltiples conexiones y mensajes.
 * @param socket_servidor El FD del servidor principal.
 * @param logger Puntero al logger para registrar eventos.
 * @param procesar_mensaje Función callback que se ejecuta cuando llega data de un cliente.
 */
void iniciar_multiplexacion(int socket_servidor, t_log* logger, bool (*procesar_mensaje)(int, t_log*));

t_paquete* crear_paquete(op_code codigo);
void agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio);
void enviar_paquete(t_paquete* paquete, int socket_cliente);
void eliminar_paquete(t_paquete* paquete);

// Recibe el buffer (la "caja" de datos) una vez que ya sabemos el código de operación
t_buffer* recibir_buffer(int socket_cliente);

// Extrae un valor genérico del buffer y avanza el offset
void extraer_de_buffer(t_buffer* buffer, void* destino, int tamanio);

// Especial para strings (porque manejan memoria dinámica)
char* extraer_string_de_buffer(t_buffer* buffer);

void eliminar_buffer(t_buffer* buffer);
void destruir_buffer(t_buffer* buffer);

/**
 * @name cliente_Handshake
 * @brief Realiza el handshake de parte del cliente, enviando desde que modulo se conecta y esperando respuesta ok = 1 de parte del servidor
 * @param socket_cliente El FD del cliente.
 * @param modulo modulo del cliente desde el que se inicia la comunicacion con el servidor.
 * @param logger Puntero al logger para registrar eventos.
 */
int cliente_Handshake(int socket_cliente, op_code codigoOperacion, t_log* logger);

char* recibir_string(int socket);

uint32_t extraer_uint32_del_buffer(t_buffer* buffer);
uint8_t extraer_uint8_del_buffer(t_buffer* buffer);

op_code recibir_operacion(int socket_cliente);

#endif /* UTILS_SOCKETS_H_ */