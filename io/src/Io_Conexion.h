#ifndef IO_CONEXION
#define IO_CONEXION

#include <utils/utils.h>
#include<stdio.h>
#include<stdlib.h>
#include<commons/log.h>
#include<commons/config.h>

extern int fd_cliente_Kernel;

/**
 * @name conectarse_a_KernelScheduler
 * @brief Inicia una conexion escuchando en una IP y puerto extraidos del config.
 * @param config Archivo de configuracion de donde se extrae datos de conexion.
 * @param logger logger
 */
void conectarse_a_KernelScheduler(t_config* config, t_log* logger);

/**
 * @name iniciar_logger
 * @brief Inicializa el logger con el nivel que se pasa como parametro y en el modulo en el que se encuentra (I/o).
 * @param level nivel con el que se inicializa el logger
 * @return puntero a t_log
 * @warning Si el archivo no existe o es inválido, se llama a exit().
 */
t_log* iniciar_logger(t_log_level level);

/**
 * @name iniciar_config
 * @brief Inicializa y carga un archivo de configuración desde disco.
 * @param path_config Ruta al archivo de configuración (relativa o absoluta).
 * @return Puntero a t_config.
 * @warning Si el archivo no existe o es inválido, se llama a exit().
 */
t_config* iniciar_config(char* path_config);

void limpiar_recursos(t_config* config, t_log* logger);


#endif /* IO_CONEXION */