typedef enum {
    INT_QUANTUM,
    INT_DESALOJO_USUARIO,
    SIN_INTERRUPCION
} t_motivo_interrupcion;

void* manejar_interrupt(void* arg);
bool check_interrupt();