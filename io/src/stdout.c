#include "stdout.h"

void manejar_stdout(char* cadena, int pid, t_log* logger){
    log_info(logger, "## PID: %d - %s", pid, cadena);
}