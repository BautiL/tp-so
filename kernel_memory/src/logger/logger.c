#include "logger.h"

t_log* logger = NULL;

void iniciar_logger() {
    logger = log_create("kernel_memory.log", "MEMORY", 1, LOG_LEVEL_INFO);
}