#include "stdin.h"

char* manejar_stdin(int cantidad, int pid, t_log* logger){
   //1. Leo la consola hasta que se apriete enter
    log_info(logger, "## PID: %d - Ingrese %d caracteres:", pid, cantidad);
    char* input = readline("> ");
    int tamanioInput = strlen(input);
    
    //Cadena de caracteres del tamaño dado (cantidad)
    char* resultado = malloc(cantidad);

    //Compruebo si es mas largo el input o cantidad
    int copia = (tamanioInput > cantidad) ? cantidad : tamanioInput;

    //Copio de input en resultado hasta cantidad-2 para poder agregar el carecter nulo
    memcpy(resultado, input, copia);

    for(int i = copia; i < cantidad; i++){
        resultado[i] = '\0';
    }

    //libero la memoria del input
    free(input);

    return resultado;
}