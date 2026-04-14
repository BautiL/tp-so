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

typedef struct {
    uint32_t size; // Tamaño del contenido
    uint32_t offset; // Posición de lectura/escritura
    void* stream; // Los bytes mágicos
} t_buffer;

typedef enum {
    HANDSHAKE_CPU = 1,
    HANDSHAKE_KERNEL = 2,
    HANDSHAKE_MEMORY = 3,
    HANDSHAKE_STICK = 4,
    HANDSHAKE_IO = 5
} op_code;

typedef struct {
    op_code codigo_operacion;
    t_buffer* buffer;
} t_paquete;

<<<<<<< HEAD
typedef enum {
    HANDSHAKE_CPU = 1,
    HANDSHAKE_KERNEL_SCHEDULER = 2,
    HANDSHAKE_KERNEL_MEMORY = 3,
    HANDSHAKE_MEMORY_STICK = 4,
    HANDSHAKE_IO = 5,
    HANDSHAKE_SWAP = 6
} op_code;
=======
>>>>>>> 27873ffc3365e07b9e30dc5ba5e2ebf1deb0bffd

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
void iniciar_multiplexacion(int socket_servidor, t_log* logger, void (*procesar_mensaje)(int, t_log*));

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


/**
 * @name cliente_Handshake
 * @brief Realiza el handshake de parte del cliente, enviando desde que modulo se conecta y esperando respuesta ok = 1 de parte del servidor
 * @param socket_cliente El FD del cliente.
 * @param modulo modulo del cliente desde el que se inicia la comunicacion con el servidor.
 * @param logger Puntero al logger para registrar eventos.
 */
int cliente_Handshake(int socket_cliente, op_code codigoOperacion, t_log* logger);

#endif /* UTILS_SOCKETS_H_ */