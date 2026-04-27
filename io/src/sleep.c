#include "sleep.h"

void manejar_sleep(int milisegundos, int pid, t_log* logger){
    int microseconds = milisegundos * 1000;
    log_info(logger, "## PID: %d - Haciendo sleep por %d milisegundos.", pid, microseconds);
    usleep(microseconds);

}

