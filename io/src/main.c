#include <utils/hello.h>
#include "Io_Conexion.h"
#include "stdin.h"
#include "stdout.h"
#include "sleep.h"

int main(int argc, char* argv[]) {
    saludar("io");

    if (argc != 3)
    {
        fprintf(stderr, "Error de ejecucion, Uso correcto: %s <config_path> <otro_param>\n", argv[0]);
        exit(EXIT_FAILURE);
    }
    
    char* pathconfig = argv[1];

   // 1. Inicializar config
    t_config* config = iniciar_config(pathconfig);

    //Me traigo el lelvel desde config
    t_log_level level = log_level_from_string(config_get_string_value(config, "LOG_LEVEL"));

    // 2. Inicializar logger
    t_log* logger = iniciar_logger(level);

    //Convierte en enum lo que se recibe como argumento 
    tipo_io tipo;
    if (strcmp(argv[2], "STDIN") == 0)
        tipo = IO_STDIN;
    else if (strcmp(argv[2], "STDOUT") == 0)
        tipo = IO_STDOUT;
    else if (strcmp(argv[2], "SLEEP") == 0)
        tipo = IO_SLEEP;
    else{ 
        log_error(logger, "Argumento incorrecto pruebe con STDIN, STDOUT, SLEEP");
        limpiar_recursos(config, logger);
        exit(EXIT_FAILURE);
    }
    // 3. Conectarse al Kernel (incluye handshake), se guarda en la variable -> int conexion_kernel = -1;
    conectarse_a_KernelScheduler(config, logger);

    // 5. Registrar IO en el Kernel: envio el tipo crudo (el Kernel ya hizo handshake)
    if (send(fd_cliente_Kernel, &tipo, sizeof(tipo), 0) == -1) {
        log_error(logger, "Error enviando registro de IO");
        limpiar_recursos(config, logger);
        exit(EXIT_FAILURE);
    }

    //4.Escuchar el kernel las peticiones de Io que deba hacer
    while (1)
    {
        //buffer stdin [pid][cantidadBytes]
        //buffer stdout [pid][size][cadenaBytes]
        //buffer sleep [pid][milisegundos]

        op_code code;
        
        if(recv(fd_cliente_Kernel, &code, sizeof(op_code), MSG_WAITALL) <= 0){
            log_error(logger, "Kernel desconectado");
            exit(EXIT_FAILURE);
        }
        
        if (code == EJECUTAR_IO){    
            t_buffer* buffer = recibir_buffer(fd_cliente_Kernel);
        
            int pid;
            extraer_de_buffer(buffer, &pid, sizeof(int));
            
            log_info(logger,"## PID: %d - Inicio de IO", pid);

            switch (tipo)
            {
            case IO_STDIN:{
                int cantidadBytes; 
                extraer_de_buffer(buffer, &cantidadBytes, sizeof(int));
                char* cadenaAMandar = manejar_stdin(cantidadBytes, pid, logger);
                t_paquete* a_enviar = crear_paquete(IO_FINALIZO);
                //[PID][size][bytes]
                agregar_a_paquete(a_enviar, &pid, sizeof(int));
                agregar_a_paquete(a_enviar, &cantidadBytes, sizeof(int));
                agregar_a_paquete(a_enviar,cadenaAMandar,cantidadBytes);
                
                enviar_paquete(a_enviar, fd_cliente_Kernel);

                eliminar_paquete(a_enviar);
                free(cadenaAMandar);
                break;
            }
            case IO_STDOUT:{
                char* cadenaBytes = extraer_string_de_buffer(buffer);
                manejar_stdout(cadenaBytes, pid, logger);
                t_paquete* a_enviar = crear_paquete(IO_FINALIZO);
                agregar_a_paquete(a_enviar, &pid, sizeof(int));
                enviar_paquete(a_enviar, fd_cliente_Kernel);
                eliminar_paquete(a_enviar);
                free(cadenaBytes);
                break;
            }
            case IO_SLEEP:{
                int milisegundos;
                extraer_de_buffer(buffer, &milisegundos, sizeof(int));
                manejar_sleep(milisegundos, pid, logger);
                t_paquete* a_enviar = crear_paquete(IO_FINALIZO);
                agregar_a_paquete(a_enviar, &pid, sizeof(int));
                enviar_paquete(a_enviar, fd_cliente_Kernel);
                eliminar_paquete(a_enviar);
                break;
            }
            default:
                log_error(logger, "Nose como llego el programa hasta aca, error en de argumento del programa");
                limpiar_recursos(config, logger);
                exit(EXIT_FAILURE);
                break;
            }
            eliminar_buffer(buffer);
            log_info(logger,"## PID: %d - Fin de IO", pid); 
        }
        else{
            log_info(logger, "Op_Code incorrecto");
        }   
    } 

    //5.Cerrar todo si es que sale del loop
    limpiar_recursos(config, logger);
    return 0;
}