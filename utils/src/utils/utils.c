#include "utils.h"
// Inicia un servidor en un puerto específico y devuelve el File Descriptor (FD)
int iniciar_servidor(char* ip, char* puerto) {
    int socket_servidor;
    struct addrinfo hints, *servinfo, *p;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;     // IPv4 o IPv6
    hints.ai_socktype = SOCK_STREAM; // TCP
    hints.ai_flags = AI_PASSIVE;     // Asigna el IP del localhost

    getaddrinfo(ip, puerto, &hints, &servinfo);

    // Iteramos por las opciones que nos devuelve getaddrinfo y nos quedamos con la primera que funcione
    for (p = servinfo; p != NULL; p = p->ai_next) {
        socket_servidor = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (socket_servidor == -1) continue;

        // Liberamos el puerto para poder reutilizarlo rápidamente en caso de reiniciar el módulo
        int yes = 1;
        setsockopt(socket_servidor, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);

        if (bind(socket_servidor, p->ai_addr, p->ai_addrlen) == -1) {
            close(socket_servidor);
            continue;
        }
        break; // Si llegamos acá, pudimos hacer el socket y el bind
    }

    listen(socket_servidor, SOMAXCONN); // Escuchamos conexiones entrantes
    freeaddrinfo(servinfo); // Ya no lo necesitamos

    return socket_servidor;
}

int esperar_cliente(int socket_servidor) {
    // Aceptamos una nueva conexión
    // accept() es bloqueante, el proceso se queda acá hasta que alguien se conecte
    int socket_cliente = accept(socket_servidor, NULL, NULL); 
    return socket_cliente;
}

int crear_conexion(char *ip, char* puerto) {
    struct addrinfo hints, *server_info;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    int result = getaddrinfo(ip, puerto, &hints, &server_info);
    if (result != 0) {
        // Log the error if a logger is available, or handle as needed
        return -1; // Error resolving address
    }

    // Creamos el socket
    int socket_cliente = socket(server_info->ai_family,
                                server_info->ai_socktype,
                                server_info->ai_protocol);

    // Nos conectamos al servidor
    if (connect(socket_cliente, server_info->ai_addr, server_info->ai_addrlen) == -1) {
        freeaddrinfo(server_info);
        close(socket_cliente);
        return -1; // Error al conectar
    }

    freeaddrinfo(server_info);
    return socket_cliente;
}

void iniciar_multiplexacion(int socket_servidor, t_log* logger, void (*procesar_mensaje)(int, t_log*)) {
    fd_set master_fds; // Conjunto maestro con todos los sockets activos
    fd_set read_fds;   // Conjunto temporal que usa select()
    int fd_max;        // El número de socket más alto

    // Vaciamos los conjuntos
    FD_ZERO(&master_fds);
    FD_ZERO(&read_fds);

    // Agregamos el socket del servidor al conjunto maestro
    FD_SET(socket_servidor, &master_fds);
    fd_max = socket_servidor;

    log_info(logger, "Iniciando multiplexación. Esperando conexiones...");

    while (1) {
        // select() modifica el conjunto que le pasamos, por eso usamos una copia (read_fds)
        read_fds = master_fds;

        // Nos bloqueamos acá hasta que pase algo en ALGUN socket
        if (select(fd_max + 1, &read_fds, NULL, NULL, NULL) == -1) {
            log_error(logger, "Error en el select()");
            exit(EXIT_FAILURE);
        }

        // Si pasamos el select, es porque alguna puerta fue golpeada. Revisamos cuál fue:
        for (int i = 0; i <= fd_max; i++) {
            if (FD_ISSET(i, &read_fds)) { // Encontramos el socket con actividad!

                if (i == socket_servidor) {
                    // 1. ACTIVIDAD EN EL SERVIDOR: Alguien nuevo se quiere conectar
                    int socket_cliente = esperar_cliente(socket_servidor);
                    if (socket_cliente != -1) {
                        FD_SET(socket_cliente, &master_fds); // Lo agregamos al maestro
                        if (socket_cliente > fd_max) {
                            fd_max = socket_cliente; // Actualizamos el máximo
                        }
                        log_info(logger, "Nueva conexión aceptada. Socket: %d", socket_cliente);
                    }
                } else {
                    // 2. ACTIVIDAD EN UN CLIENTE: Llegó un mensaje o se desconectó
                    // En lugar de hacer recv acá, le pasamos la pelota a tu módulo
                    // usando la función callback que nos pasaron por parámetro.
                    procesar_mensaje(i, logger);
                    
                    // Nota: Si el cliente se desconecta, tu función 'procesar_mensaje' 
                    // debería detectar que recv devolvió 0 o -1, cerrar el socket (close(i)) 
                    // y luego sacarlo del set maestro con: FD_CLR(i, &master_fds);
                }
            }
        }
    }
}

t_paquete* crear_paquete(op_code codigo) {
    t_paquete* paquete = malloc(sizeof(t_paquete));
    paquete->codigo_operacion = codigo;
    paquete->buffer = malloc(sizeof(t_buffer));
    paquete->buffer->size = 0;
    paquete->buffer->offset = 0;
    paquete->buffer->stream = NULL;
    return paquete;
}

void agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio) {
    // Reasignamos memoria para el nuevo tamaño
    paquete->buffer->stream = realloc(paquete->buffer->stream, paquete->buffer->size + tamanio);
    
    // Copiamos el valor al final del stream actual
    memcpy(paquete->buffer->stream + paquete->buffer->size, valor, tamanio);
    
    paquete->buffer->size += tamanio;
}

void* serializar_paquete(t_paquete* paquete, int bytes) {
    // El tamaño total es: op_code (4 bytes) + size del buffer (4 bytes) + el stream
    void* a_enviar = malloc(bytes);
    int desplazamiento = 0;

    memcpy(a_enviar + desplazamiento, &(paquete->codigo_operacion), sizeof(int));
    desplazamiento += sizeof(int);
    memcpy(a_enviar + desplazamiento, &(paquete->buffer->size), sizeof(int));
    desplazamiento += sizeof(int);
    memcpy(a_enviar + desplazamiento, paquete->buffer->stream, paquete->buffer->size);

    return a_enviar;
}

void enviar_paquete(t_paquete* paquete, int socket_cliente) {
    int bytes = paquete->buffer->size + 2 * sizeof(int);
    void* a_enviar = serializar_paquete(paquete, bytes);

    send(socket_cliente, a_enviar, bytes, 0);

    free(a_enviar);
}


t_buffer* recibir_buffer(int socket_cliente) {
    t_buffer* buffer = malloc(sizeof(t_buffer));

    // 1. Primero recibimos el tamaño del buffer (que mandamos en enviar_paquete)
    recv(socket_cliente, &(buffer->size), sizeof(int), MSG_WAITALL);

    // 2. Pedimos memoria para el contenido y lo recibimos
    buffer->stream = malloc(buffer->size);
    recv(socket_cliente, buffer->stream, buffer->size, MSG_WAITALL);
    
    buffer->offset = 0; // Arrancamos a leer desde el principio
    return buffer;
}

void extraer_de_buffer(t_buffer* buffer, void* destino, int tamanio) {
    // Copiamos del stream al destino, partiendo desde el offset actual
    memcpy(destino, buffer->stream + buffer->offset, tamanio);
    
    // Avanzamos el offset para la próxima extracción
    buffer->offset += tamanio;
}

char* extraer_string_de_buffer(t_buffer* buffer) {
    int length;
    
    // 1. Extraemos el tamaño de la cadena
    extraer_de_buffer(buffer, &length, sizeof(int));

    // Validamos que no llegue basura por desalineación de red
    if (length <= 0) {
        // Devolvemos un string vacío dinámico para que el free() no explote
        return strdup(""); 
    }

    // 2. Pedimos memoria: SIEMPRE +1 para el terminador nulo ('\0')
    char* valor = malloc(length + 1);
    
    // 3. Extraemos el texto
    extraer_de_buffer(buffer, valor, length);
    
    // 4. Sellamos la cadena para evitar desbordamientos de memoria
    valor[length] = '\0';
    
    return valor;
}

void eliminar_buffer(t_buffer* buffer) {
    free(buffer->stream);
    free(buffer);
}

void destruir_buffer(t_buffer* buffer) {
    eliminar_buffer(buffer);
}

int cliente_Handshake(int socket_cliente, op_code codigoOperacion, t_log* logger){
    //Envio el modulo desde el cual se envia el mensaje 
    if(send(socket_cliente, &codigoOperacion,sizeof(op_code), 0) == -1){
        log_error(logger, "Error enviando hanshake");
    }
    
    //Espero respuesta de parte del servidor 
    op_code respuesta;
    int err = recv(socket_cliente, &respuesta, sizeof(op_code), MSG_WAITALL);

    if(err <= 0){
        log_error(logger, "Error recibiendo respuesta del servidor");
        return -1;
    }
    if(respuesta != HANDSHAKE_OK){
        log_error(logger, "Handshake Rechazado");
        return -1;
    }

    log_info(logger, "Handshake OK");

    return 1;
}

void eliminar_paquete(t_paquete* paquete) {
    free(paquete->buffer->stream);
    free(paquete->buffer);
    free(paquete);
}
char* recibir_string(int socket) {
    uint32_t tamanio;
    // 1. Recibimos el tamaño (Si da error, devolvemos NULL)
    if (recv(socket, &tamanio, sizeof(uint32_t), MSG_WAITALL) <= 0) {
        return NULL; 
    }

    // 2. Preparamos la memoria
    char* texto = malloc(tamanio + 1);

    // 3. Recibimos el texto real
    if (recv(socket, texto, tamanio, MSG_WAITALL) <= 0) {
        free(texto);
        return NULL;
    }

    texto[tamanio] = '\0';
    return texto;
}

uint32_t extraer_uint32_del_buffer(t_buffer* buffer) {
    uint32_t valor;
    extraer_de_buffer(buffer, &valor, sizeof(uint32_t));
    return valor;
}

uint8_t extraer_uint8_del_buffer(t_buffer* buffer) {
    uint8_t valor;
    extraer_de_buffer(buffer, &valor, sizeof(uint8_t));
    return valor;
}

op_code recibir_operacion(int socket_cliente) {
    op_code cod_op;
    // Recibimos solo el int que representa la operación
    if (recv(socket_cliente, &cod_op, sizeof(op_code), MSG_WAITALL) > 0) {
        return cod_op;
    } else {
        close(socket_cliente);
        return -1; // Retornamos -1 si el cliente se desconectó o hubo un error
    }
}