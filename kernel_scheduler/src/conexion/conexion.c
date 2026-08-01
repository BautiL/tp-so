#include "conexion.h"
#include "proceso/estados.h"
#include "manager_io.h"
#include "manager_cpu.h"
#include "globals.h"
#include "planificacion/planificador.h"
#include "planificacion/kernel_mutex.h"

int fd_servidor_kernel = -1;
int fd_cliente_kernel_Memory = -1;

t_list* procesos_creandose = NULL;
pthread_mutex_t mutex_procesos_creandose = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_envio_kernel_memory = PTHREAD_MUTEX_INITIALIZER;

sem_t sem_memoria_disponible;


//inicializacion

void inicializar_listas_y_semaforos_auxiliares_de_conexion(){
    procesos_creandose = list_create();
    mem_allocs_holdeados = list_create();
    pids_fallidos_esta_ronda = list_create();
    sem_init(&sem_memoria_disponible,0,0);
    sem_init(&sem_fin_compactacion, 0, 0);
}

//envio
void enviar_proceso_a_cpu(int cpu_socket, t_pcb* pcb) {
    t_paquete* paquete = crear_paquete(EJECUTAR_PROCESO);
    pthread_mutex_lock(&(pcb->mutex_pcb));
    agregar_a_paquete(paquete, &pcb->pid, sizeof(int));
    pthread_mutex_unlock(&(pcb->mutex_pcb));
    enviar_paquete(paquete, cpu_socket);
    eliminar_paquete(paquete);

    t_cpu* cpu = buscar_cpu_por_socket(cpu_socket);

    log_info(logger, "## (%d) Enviado a CPU %d", pcb->pid, cpu->id_cpu);
}

void esperar_si_compactando(){
    pthread_mutex_lock(&mutex_compactacion);
    while (compactacion_activada) {
        pthread_cond_wait(&cond_compactacion_finalizada, &mutex_compactacion);
    }
    pthread_mutex_unlock(&mutex_compactacion);
}

void enviar_inicio_de_proceso_a_memoria(char* path, int pid){
    log_info(logger, "Enviando solicitud de creación de proceso a Kernel Memory: PID=%d, Path=%s", pid, path);
    t_paquete* rutaInicial = crear_paquete(CREAR_PROCESO);
    
    agregar_a_paquete(rutaInicial, &pid, sizeof(int));
    
    int len = strlen(path) + 1; 
    agregar_a_paquete(rutaInicial, &len, sizeof(int));
    agregar_a_paquete(rutaInicial, path, len);
    
    esperar_si_compactando();
    pthread_mutex_lock(&mutex_envio_kernel_memory);
    enviar_paquete(rutaInicial, fd_cliente_kernel_Memory);
    pthread_mutex_unlock(&mutex_envio_kernel_memory);
    eliminar_paquete(rutaInicial);
}

void enviar_suspension_a_memoria(int pid){
    t_paquete* paquete = crear_paquete(SUSPENDER_PROCESO);
    agregar_a_paquete(paquete,&pid,sizeof(int));
    pthread_mutex_lock(&mutex_envio_kernel_memory);
    enviar_paquete(paquete,fd_cliente_kernel_Memory);
    pthread_mutex_unlock(&mutex_envio_kernel_memory);
    eliminar_paquete(paquete);
}

//helpers

char* syscall_a_string(t_syscalls syscall){
    switch (syscall)
    {
    case MUTEX_CREATE:
        return "MUTEX_CREATE";
        break;
    case MUTEX_LOCK:
        return "MUTEX_LOCK";
        break;
    case MUTEX_UNLOCK:
        return "MUTEX_UNLOCK";
        break;
    case MEM_ALLOC:
        return "MEM_ALLOC";
        break;
    case MEM_FREE:
        return "MEM_FREE";
        break;
    case SLEEP:
        return "SLEEP";
        break;
    case STDIN:
        return "STDIN";
        break;
    case STDOUT:
        return "STDOUT";
        break;
    case INIT_PROC:
        return "INIT_PROC";
        break;
    case EXIT:
        return "EXIT";
        break;
    default:
        return "Syscall INVALIDA";
        break;
    }
}

void intentar_compactar()
{
    pthread_mutex_lock(&mutex_compactacion);

    if(!compactacion_activada)
    {
        //log_info(logger,"SALE 1");
        pthread_mutex_unlock(&mutex_compactacion);
        return;
    }

    if(syscalls_no_bloqueantes_en_curso > 0)
    {
        //log_info(logger,"SALE 2");
        pthread_mutex_unlock(&mutex_compactacion);
        return;
    }

    if(!todas_cpus_libres())
    {
        //log_info(logger,"SALE 3");
        pthread_mutex_unlock(&mutex_compactacion);
        return;
    }

    if(confirmacion_compactacion_enviada)
    {
        //log_info(logger,"SALE 4");
        pthread_mutex_unlock(&mutex_compactacion);
        return;
    }

    confirmacion_compactacion_enviada = true;

    pthread_mutex_unlock(&mutex_compactacion);

    op_code codigo = LISTO_PARA_COMPACTAR;
    pthread_mutex_lock(&mutex_envio_kernel_memory);
    send(fd_cliente_kernel_Memory, &codigo, sizeof(op_code), 0);
    pthread_mutex_unlock(&mutex_envio_kernel_memory);
}

static void iniciar_syscall_no_bloqueante()
{
    pthread_mutex_lock(&mutex_compactacion);

    syscalls_no_bloqueantes_en_curso++;

    pthread_mutex_unlock(&mutex_compactacion);
}

static void finalizar_syscall_no_bloqueante()
{
    pthread_mutex_lock(&mutex_compactacion);

    if(syscalls_no_bloqueantes_en_curso > 0)
    {
        syscalls_no_bloqueantes_en_curso--;
    }
    bool hay_compactacion =compactacion_activada && syscalls_no_bloqueantes_en_curso == 0 && !desalojos_enviados;
    

    if(hay_compactacion)
    {
        desalojos_enviados = true;
    }

    pthread_mutex_unlock(&mutex_compactacion);

    if(hay_compactacion)
    {
        pthread_mutex_lock(&mutex_cpus);

        for(int i=0; i<list_size(lista_cpus) ;i++)
        {
            t_cpu* cpu = list_get(lista_cpus,i);

            if(cpu->pid_ejecutando == -1)
                continue;

            enviar_interrupcion(cpu,cpu->pid_ejecutando,INTERRUPCION_DESALOJO_POR_COMPACTACION);
        }

        pthread_mutex_unlock(&mutex_cpus);
    }

    intentar_compactar();
}

static void abortar_proceso_por_fallo_memoria(uint32_t pid, char* motivo) {
    t_pcb* pcb = buscar_pcb_block_por_pid(pid);

    if (pcb != NULL) {
        log_error(logger, "## (%d) %s. Proceso finalizado.", pid, motivo);
        mover_block_a_exit(pcb);
    } else if ((pcb = buscar_pcb_ready_por_pid(pid)) != NULL) {
        log_error(logger, "## (%d) %s. Proceso finalizado (estaba en READY).", pid, motivo);
        mover_ready_a_exit(pcb);
    } else if ((pcb = buscar_pcb_exec_por_pid(pid)) != NULL) {
        log_error(logger, "## (%d) %s. Proceso finalizado (estaba en EXEC).", pid, motivo);
        mover_exec_a_exit(pcb);
    } else {
        log_warning(logger, "## (%d) %s pero no se encontró el PCB en ningún estado conocido.", pid, motivo);
        return;
    }

    t_paquete* paquete = crear_paquete(FINALIZAR_PROCESO);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    pthread_mutex_lock(&mutex_envio_kernel_memory);
    enviar_paquete(paquete, fd_cliente_kernel_Memory);
    pthread_mutex_unlock(&mutex_envio_kernel_memory);
    eliminar_paquete(paquete);
}
//conexion con memory
t_pcb* remover_pcb_por_pid(t_list* lista, int pid)
{
    for(int i = 0; i < list_size(lista); i++)
    {
        t_pcb* pcb = list_get(lista, i);
        pthread_mutex_lock(&(pcb->mutex_pcb));
        if(pcb->pid == pid)
        {
            pthread_mutex_unlock(&(pcb->mutex_pcb));
            return list_remove(lista, i);
        }
        pthread_mutex_unlock(&(pcb->mutex_pcb));
    }
    return NULL;
}

void* escuchar_kernel_memory(void* arg){
    (void)arg;
    while(1){
        op_code cod_op;
        if(recv(fd_cliente_kernel_Memory,&cod_op,sizeof(op_code),MSG_WAITALL) <= 0){
            log_error(logger,"Kernel Memory desconectado");
            break;
        }
        switch(cod_op){
            case MEMORIA_CORRUPTA:{
                pthread_mutex_lock(&mutex_bsod);
                bsod_activado = true;
                pthread_mutex_unlock(&mutex_bsod);
                manejar_bsod();
                break;
            }
            case LECTURA_OK: {
                t_buffer* buffer = recibir_buffer(fd_cliente_kernel_Memory);
                
                int pid;
                int cantidad_bytes;
                extraer_de_buffer(buffer, &pid, sizeof(int));
                extraer_de_buffer(buffer, &cantidad_bytes, sizeof(int));
                
                void* texto = malloc(cantidad_bytes);
                extraer_de_buffer(buffer, texto, cantidad_bytes);
                eliminar_buffer(buffer);

                //busca en cola de block
                t_pcb* pcb = buscar_pcb_block_por_pid(pid);
                
                // 2. Si no está busca en susp block
                if (pcb == NULL) {
                    pcb = buscar_pcb_por_pid(pid, estado_suspend_block); 
                }

                if(pcb != NULL) {
                    t_paquete* paquete = crear_paquete(EJECUTAR_IO);
                    
                    agregar_a_paquete(paquete, &pid, sizeof(int));
                    agregar_a_paquete(paquete, &cantidad_bytes, sizeof(int));
                    agregar_a_paquete(paquete, texto, cantidad_bytes);
                    
                    pthread_mutex_lock(&(pcb->mutex_pcb));
                    enviar_paquete(paquete, pcb->socket_io_asignada);
                    pthread_mutex_unlock(&(pcb->mutex_pcb));
                    eliminar_paquete(paquete);
                } else {
                    log_warning(logger, "Recibido LECTURA_OK pero el PID %d no está bloqueado ni suspendido.", pid);
                }
                
                free(texto);
                break;
            }
            case PROCESO_CREADO_OK:{
                t_buffer* buffer = recibir_buffer(fd_cliente_kernel_Memory);
                int pid;
                extraer_de_buffer(buffer, &pid, sizeof(int));
                pthread_mutex_lock(&mutex_procesos_creandose);
                t_pcb* pcb = remover_pcb_por_pid(procesos_creandose, pid);
                pthread_mutex_unlock(&mutex_procesos_creandose);
                if(pcb == NULL){
                    eliminar_buffer(buffer);
                    break;
                }
                log_info(logger, "## (%d) Se crea el proceso - Estado: NEW", pcb->pid);
                agregar_a_new(pcb);
                eliminar_buffer(buffer);
                break;
            }
            case MEMORIA_DISPONIBLE:{
                //todo como memoria disponible puede ser que sea una compactacion, en caso de que compactacion este activada
                //actuar, si no se esta compactando no actuar (Al final lo hacemos en otro opcode)
                sem_post(&sem_memoria_disponible);
                t_buffer* buffer = recibir_buffer(fd_cliente_kernel_Memory);
                eliminar_buffer(buffer);
                break;
            }
            case DESUSPENSION_OK:{
                t_buffer* buffer = recibir_buffer(fd_cliente_kernel_Memory);
                uint32_t pid_recibido = extraer_uint32_del_buffer(buffer);
                eliminar_buffer(buffer);

                t_pcb* pcb = buscar_pcb_por_pid(pid_recibido, estado_suspend_ready);

                if(pcb != NULL){
                    mover_suspend_ready_a_ready(pcb);
                    log_info(logger, "PID %d desuspendido con éxito y movido a READY", pcb->pid);
                }

                pthread_mutex_lock(&mutex_desuspension);
                desuspension_en_curso = false;
                pid_en_desuspension = -1;
                pthread_mutex_unlock(&mutex_desuspension);

                sem_post(&sem_memoria_disponible);
            
                break;
            }
            case DESUSPENSION_NO:{
                pthread_mutex_lock(&mutex_desuspension);
                int pid_que_fallo = pid_en_desuspension;
                desuspension_en_curso = false;
                pid_en_desuspension = -1;
                pthread_mutex_unlock(&mutex_desuspension);

                int* copia = malloc(sizeof(int));
                *copia = pid_que_fallo;
                pthread_mutex_lock(&mutex_pids_fallidos);
                list_add(pids_fallidos_esta_ronda, copia);
                pthread_mutex_unlock(&mutex_pids_fallidos);

                intentar_desuspender(); // sigue con el próximo de la lista ordenada
                break;
            }
            case COMPACTACION:{
                activar_compactacion();
                log_info(logger, "## Inicio de compactación");

                t_buffer* buffer = recibir_buffer(fd_cliente_kernel_Memory);
                int pid_trigger;
                extraer_de_buffer(buffer, &pid_trigger, sizeof(int));
                eliminar_buffer(buffer);
                pid_esperando_compactacion = pid_trigger;

                pthread_mutex_lock(&mutex_compactacion);
                bool evictar_ya = (syscalls_no_bloqueantes_en_curso == 0) && !desalojos_enviados;
                if (evictar_ya) desalojos_enviados = true;
                pthread_mutex_unlock(&mutex_compactacion);

                if (evictar_ya){
                    pthread_mutex_lock(&mutex_cpus);
                        for (int i = 0; i < list_size(lista_cpus); i++){
                            t_cpu* cpu = list_get(lista_cpus, i);
                            if (cpu->pid_ejecutando == -1) continue; // libre real o reservada
                            enviar_interrupcion(cpu, cpu->pid_ejecutando, INTERRUPCION_DESALOJO_POR_COMPACTACION);
                        }
                pthread_mutex_unlock(&mutex_cpus);

                intentar_compactar(); // por si no había nada que desalojar
                }
                break;
            }
            case COMPACTACION_FINALIZADA:{
                pthread_mutex_lock(&mutex_compactacion);
                compactacion_activada = false;
                pthread_cond_broadcast(&cond_compactacion_finalizada);
                pthread_mutex_unlock(&mutex_compactacion);
                confirmacion_compactacion_enviada = false;

                pthread_mutex_lock(&mutex_compactacion);
                desalojos_enviados = false;
                syscalls_no_bloqueantes_en_curso = 0;
                pthread_mutex_unlock(&mutex_compactacion);
                pid_esperando_compactacion = -1;

                log_info(logger,"## Fin de compactación");

                pthread_mutex_lock(&mutex_mem_allocs_holdeados);
                while (!list_is_empty(mem_allocs_holdeados)){
                    
                    t_mem_alloc_pendiente* pendiente = list_remove(mem_allocs_holdeados, 0);

                    t_paquete* a_enviar = crear_paquete(CREAR_SEGMENTO);
                    agregar_a_paquete(a_enviar, &pendiente->pid, sizeof(int));
                    agregar_a_paquete(a_enviar, &pendiente->id_segmento, sizeof(int));
                    agregar_a_paquete(a_enviar, &pendiente->tamanio, sizeof(int));
                    pthread_mutex_lock(&mutex_envio_kernel_memory);
                    enviar_paquete(a_enviar, fd_cliente_kernel_Memory);
                    pthread_mutex_unlock(&mutex_envio_kernel_memory);
                    eliminar_paquete(a_enviar);

                    free(pendiente);
                }
                pthread_mutex_unlock(&mutex_mem_allocs_holdeados);

                sem_post(&sem_fin_compactacion);
                sem_post(&sem_memoria_disponible);
                break;
            }
            case ESCRITURA_OK: {
                t_buffer* buffer = recibir_buffer(fd_cliente_kernel_Memory);
                uint32_t pid = extraer_uint32_del_buffer(buffer);
                eliminar_buffer(buffer);

                t_pcb* pcb = buscar_pcb_block_por_pid(pid);
                
                if (pcb != NULL) {
                    mover_block_a_ready(pcb);
                    log_info(logger, "Escritura IO finalizada -> PID %d a READY", pid);
                } else {
                    pcb = buscar_pcb_por_pid(pid, estado_suspend_block);
                    if (pcb != NULL) {
                        mover_suspend_block_a_suspend_ready(pcb);
                        log_info(logger, "Escritura IO finalizada -> PID %d a SUSPEND_READY (Opción B)", pid);
                    }
                }
                break;
            }

            case ESCRITURA_NO: {
                t_buffer* buffer = recibir_buffer(fd_cliente_kernel_Memory);
                uint32_t pid = extraer_uint32_del_buffer(buffer);
                eliminar_buffer(buffer);

                abortar_proceso_por_fallo_memoria(pid, "Fallo de escritura en Memoria (Segmentation Fault u OOM)");
                break;
            }
            case LECTURA_NO: {
                t_buffer* buffer = recibir_buffer(fd_cliente_kernel_Memory);
                uint32_t pid = extraer_uint32_del_buffer(buffer);
                eliminar_buffer(buffer);

                abortar_proceso_por_fallo_memoria(pid, "Fallo de lectura en Memoria (Segmentation Fault u OOM)");
                break;
            }
            case CREACION_OK:{
                t_buffer* buffer = recibir_buffer(fd_cliente_kernel_Memory);
                int pid;
                extraer_de_buffer(buffer, &pid, sizeof(int));
                eliminar_buffer(buffer);

                t_pcb* pcb = buscar_pcb_exec_por_pid(pid);
                if (pcb != NULL){
                    pthread_mutex_lock(&(pcb->mutex_pcb));
                    pcb->esperando_memoria = false;
                    pthread_mutex_unlock(&(pcb->mutex_pcb));
                    t_cpu* cpu = buscar_cpu_reservada_para_pid(pid);
                    pthread_mutex_lock(&mutex_compactacion);
                
                if (cpu == NULL){
                    pthread_mutex_unlock(&mutex_compactacion);
                    mover_exec_a_ready(pcb);
                    
                } 
                else if(compactacion_activada){
                    pthread_mutex_unlock(&mutex_compactacion);
                    // se disparó otra compactación mientras esperábamos: se
                    // pierde el "asiento" reservado, vuelve a la cola
                    pthread_mutex_lock(&mutex_cpus);
                    cpu->esperando_syscall_no_bloqueante = false;
                    cpu->pid_de_la_syscall_no_bloqueante = -1;
                    pthread_mutex_unlock(&mutex_cpus);
                    mover_de_exec_al_principio_de_la_cola_ready(pcb);
                }
                else {
                    pthread_mutex_unlock(&mutex_compactacion);
                    reanudar_en_cpu_reservada(cpu, pcb);
                }
                } 
                else{
                    pcb = buscar_pcb_ready_por_pid(pid);
                    if (pcb != NULL) {
                        pthread_mutex_lock(&(pcb->mutex_pcb));
                        pcb->esperando_memoria = false;
                        pthread_mutex_unlock(&(pcb->mutex_pcb));
                    }
                }
                break;
            }
            case CREACION_NO:{
                t_buffer* buffer = recibir_buffer(fd_cliente_kernel_Memory);
                int pid;
                extraer_de_buffer(buffer, &pid, sizeof(int));
                eliminar_buffer(buffer);

                t_pcb* pcb = buscar_pcb_exec_por_pid(pid);
                if(pcb == NULL) pcb = buscar_pcb_ready_por_pid(pid);
                if(pcb == NULL) break;

                pthread_mutex_lock(&(pcb->mutex_pcb));
                pcb->esperando_memoria = false;
                pthread_mutex_unlock(&(pcb->mutex_pcb));
                log_error(logger, "## (%d) Out of Memory - Enviando a EXIT", pid);

                t_paquete* paquete = crear_paquete(FINALIZAR_PROCESO);
                agregar_a_paquete(paquete, &pid, sizeof(int));
                pthread_mutex_lock(&mutex_envio_kernel_memory);
                enviar_paquete(paquete, fd_cliente_kernel_Memory);
                pthread_mutex_unlock(&mutex_envio_kernel_memory);
                eliminar_paquete(paquete);

                // Limpiar la reserva (ya estaba libre desde que se reservó)
                t_cpu* cpu = buscar_cpu_reservada_para_pid(pid);
                if (cpu != NULL){
                    pthread_mutex_lock(&mutex_cpus);
                    cpu->esperando_syscall_no_bloqueante = false;
                    cpu->pid_de_la_syscall_no_bloqueante = -1;
                    pthread_mutex_unlock(&mutex_cpus);
                }

                mover_exec_a_exit(pcb);
                break;
            }   
            case SEGMENTO_ELIMINADO:{
                sem_post(&sem_memoria_disponible);
                
                t_buffer* buffer = recibir_buffer(fd_cliente_kernel_Memory);
                int pid;
                extraer_de_buffer(buffer, &pid, sizeof(int));
                eliminar_buffer(buffer);

                t_pcb* pcb = buscar_pcb_exec_por_pid(pid);
                if(pcb == NULL) pcb = buscar_pcb_ready_por_pid(pid);
                if(pcb == NULL) break;

                pthread_mutex_lock(&(pcb->mutex_pcb));
                pcb->esperando_memoria = false;
                pthread_mutex_unlock(&(pcb->mutex_pcb));

                log_info(logger, "Segmento de pid: %d eliminado correctamente", pid);

                t_cpu* cpu = buscar_cpu_reservada_para_pid(pid);

                if(cpu != NULL){
                    reanudar_en_cpu_reservada(cpu, pcb);
                }else{
                    mover_exec_a_ready(pcb);
                }
                finalizar_syscall_no_bloqueante();
                break;
            }
            case SUSPENSION_OK: {
                t_buffer* buffer = recibir_buffer(fd_cliente_kernel_Memory);
                eliminar_buffer(buffer);
                log_info(logger, "Suspensión exitosa.");
                break;
            }
            case SUSPENSION_NO: {
                t_buffer* buffer = recibir_buffer(fd_cliente_kernel_Memory);
                uint32_t pid = extraer_uint32_del_buffer(buffer);
                eliminar_buffer(buffer);

                t_pcb* pcb = buscar_pcb_block_por_pid(pid);

                if (pcb != NULL) {
                    pthread_mutex_lock(&mutex_block);
                    pthread_mutex_lock(&(pcb->mutex_pcb));
                    if (pcb->estado == SUSP_BLOCK) {
                        pcb->estado = BLOCK;
                        log_error(logger, "## (%d) No se pudo suspender (SWAP lleno). Vuelve a BLOCK.", pid);
                    }
                    pthread_mutex_unlock(&(pcb->mutex_pcb));
                    pthread_mutex_unlock(&mutex_block);

                    iniciar_timer_suspension(pcb, pcb->ciclo_bloqueo);
                } else {
                    log_warning(logger, "SUSPENSION FALLIDA del PID %d pero no se encontró el pcb.", pid);
                }
                break;
            }    
            default:
                log_warning(logger,"Operacion desconocida de Memory");
                break; 
        }
    }
    return NULL;
}

void conectarse_a_KernelMemory(t_config* config){
    char *ip_kernel_Memory = config_get_string_value(config,"IP_ESCUCHA_KERNEL_MEMORY");
    char *puerto_kernel_Memory =config_get_string_value(config,"PUERTO_ESCUCHA_KERNEL_MEMORY");

    fd_cliente_kernel_Memory = crear_conexion(ip_kernel_Memory,puerto_kernel_Memory);
    if (fd_cliente_kernel_Memory == -1)
    {
        log_error(logger,"No se pudo establecer conexion con el kernel Memory de ip:%s y puerto %s",ip_kernel_Memory,puerto_kernel_Memory);

        limpiar_recursos(config);

        exit(EXIT_FAILURE);
    }
    
    log_info(logger, "## Conectado a Kernel Memory");

    if (cliente_Handshake(fd_cliente_kernel_Memory, HANDSHAKE_KERNEL_SCHEDULER, logger) == -1)
    {
        log_error(logger,"Hanshake rechazado");
        limpiar_recursos(config);
        exit(EXIT_FAILURE);
    }
    
    pthread_t hilo_memory;
    pthread_create(&hilo_memory,NULL,escuchar_kernel_memory,NULL);
    pthread_detach(hilo_memory);    
}

//servidor kernel
void iniciar_servidor_Kernel(t_config* config){
    //Busco ip y puerto de escucha
    char *ip = config_get_string_value(config, "IP_ESCUCHA_KERNEL_SCHEDULER");
    char *puerto = config_get_string_value(config, "PUERTO_ESCUCHA_KERNEL_SCHEDULER");
    //inicio servidor en ese ip y en ese puerto 
    fd_servidor_kernel = iniciar_servidor(ip, puerto);
    //compruebo que se halla iniciado correctamente
    if (fd_servidor_kernel == -1)
    {
        log_error(logger, "Error al intentar iniciar el servidor del Kernel Scheduler");
        exit(EXIT_FAILURE);
    }

    //While para aceptar conexiones
    while(1){
        int socket_cliente = accept(fd_servidor_kernel, NULL, NULL);

        if(socket_cliente >= 0){
            //Guarda en una variable diferente el socket_cliente
            t_args* args = malloc(sizeof(t_args));
            args->socket = socket_cliente;
            
            //Creo hilos, se atienden en atender_cliente
            pthread_t thread;
            pthread_create(&thread, NULL, atender_cliente, args);
            pthread_detach(thread);
        }
        else{
            log_error(logger, "Error al aceptar conexiones");
        }
    }
}

// ===================== Atencion de clientes =====================

//Handlers para mejorar la funcion atender cliente
static void handle_handshake_io(int socket_cliente){
            int handshakeIo = HANDSHAKE_OK;
            log_info(logger,"## IO Conectada");
        
            send(socket_cliente, &handshakeIo, sizeof(int),0);
            
            tipo_io tipo;
            recv(socket_cliente, &tipo, sizeof(tipo_io), MSG_WAITALL);

            t_io* nueva_io = malloc(sizeof(t_io));
            nueva_io->socket = socket_cliente;
            nueva_io->tipo = tipo;
            nueva_io->libre = true;
            
            switch(tipo){
                case IO_STDIN:
                    pthread_mutex_lock(&mutex_io_stdin);
                    list_add(lista_io_stdin, nueva_io);
                    pthread_mutex_unlock(&mutex_io_stdin);
                    sem_post(&sem_io_stdin_disponible);
                    break;
                case IO_STDOUT:
                    pthread_mutex_lock(&mutex_io_stdout);
                    list_add(lista_io_stdout, nueva_io);
                    pthread_mutex_unlock(&mutex_io_stdout);
                    sem_post(&sem_io_stdout_disponible);
                    break;
                case IO_SLEEP:
                    pthread_mutex_lock(&mutex_io_sleep);
                    list_add(lista_io_sleep, nueva_io);
                    pthread_mutex_unlock(&mutex_io_sleep);
                    sem_post(&sem_io_sleep_disponible);
                    break;
                case IO_NINGUNA:
                    break;
            }
}

static void handle_fin_io(int socket_cliente){
    t_buffer* buffer = recibir_buffer(socket_cliente);
    int pid;
    extraer_de_buffer(buffer, &pid, sizeof(int));

    t_pcb* pcb = buscar_pcb_block_por_pid(pid);

    if (pcb == NULL) {
        pcb = buscar_pcb_por_pid(pid, estado_suspend_block);
    }

    if (pcb == NULL) {
        // El proceso ya no está BLOCK ni SUSP_BLOCK: probablemente ya se
        // desuspendió antes de que terminara la IO real. Igual tenemos que
        // liberar el recurso de IO, si no queda marcado como ocupado para
        // siempre y frena a los próximos procesos que pidan este tipo de IO.
        log_warning(logger, "IO_FINALIZO tardío del PID %d (ya no está bloqueado). Liberando IO %d de todas formas.", pid, socket_cliente);

        // Buscamos en las 3 listas de IO cuál es la que tiene este socket
        t_io* io = buscar_io_por_socket(lista_io_stdin, socket_cliente);
        tipo_io tipo = IO_STDIN;
        if (io == NULL) { io = buscar_io_por_socket(lista_io_stdout, socket_cliente); tipo = IO_STDOUT; }
        if (io == NULL) { io = buscar_io_por_socket(lista_io_sleep, socket_cliente); tipo = IO_SLEEP; }

        if (io != NULL) {
            liberar_io(tipo, socket_cliente);
        }

        eliminar_buffer(buffer);
        return;
    }

    manejar_fin_io(pcb, socket_cliente, buffer);
    eliminar_buffer(buffer);
}


static void handle_handshake_cpu(int socket_cliente){
    int handshakeCpu = 1, id;
    recv(socket_cliente, &id, sizeof(int), MSG_WAITALL);
    log_info(logger, "## CPU %d Conectada", id);

            send(socket_cliente, &handshakeCpu, sizeof(int),0);
            t_cpu* cpu = malloc(sizeof(t_cpu));
            cpu->id_cpu = id;
            cpu->socket = socket_cliente;
            cpu->libre = true;
            cpu->pid_ejecutando = -1;
            cpu->rafaga_id = 0;
            cpu->esperando_syscall_no_bloqueante = false;
            cpu->pid_de_la_syscall_no_bloqueante = -1; 

            pthread_mutex_lock(&mutex_cpus);
            list_add(lista_cpus,cpu);
            pthread_mutex_unlock(&mutex_cpus);
            sem_post(&cpus_libres); 

            pthread_mutex_lock(&mutex_cantidad_total_cpus);
            cantidad_total_cpus++;
            pthread_mutex_unlock(&mutex_cantidad_total_cpus);
            
}

static void handle_proceso_desalojado(int socket_cliente){
    t_buffer* buffer = recibir_buffer(socket_cliente);
    t_motivo_desalojo motivo;
    extraer_de_buffer(buffer, &motivo, sizeof(t_motivo_desalojo));
    int pid;
    extraer_de_buffer(buffer, &pid, sizeof(int));

    switch (motivo)
    {
    case DESALOJO_POR_FIN_DE_QUANTUM:{
        t_pcb* pcb = buscar_pcb_exec_por_pid(pid);
        log_info(logger, "## (%d) - Desalojado por fin de quantum", pid);
        mover_exec_a_ready(pcb);
        liberar_cpu(socket_cliente);
        eliminar_buffer(buffer);
        intentar_compactar();
        break;
    }
    case DESALOJO_POR_PRIORIDAD:{
        t_pcb* pcb = buscar_pcb_exec_por_pid(pid);

        mover_exec_a_ready(pcb);
        liberar_cpu(socket_cliente);
        eliminar_buffer(buffer);
        intentar_compactar();
        break;
    }
    case DESALOJO_POR_COMPACTACION:{
        t_pcb* pcb = buscar_pcb_exec_por_pid(pid);
        mover_de_exec_al_principio_de_la_cola_ready(pcb);
        liberar_cpu(socket_cliente);
        eliminar_buffer(buffer);

        intentar_compactar();
        break;
    }
    default:
        break;
    }
}

static void handle_syscall(int socket_cliente){
    t_buffer* buffer = recibir_buffer(socket_cliente);
    t_syscalls syscall;
    extraer_de_buffer(buffer, &syscall, sizeof(t_syscalls));

    int pid;
    extraer_de_buffer(buffer, &pid, sizeof(int));
    char* sys = syscall_a_string(syscall);
    log_info(logger, "## (%d) - Solicitó syscall: %s",pid,sys);
    t_pcb* pcb = buscar_pcb_exec_por_pid(pid);
    switch (syscall)
    {
    case MUTEX_CREATE:{ 
        iniciar_syscall_no_bloqueante();
        char* nombre = extraer_string_de_buffer(buffer);
        t_mutex_kernel* mutex = crear_mutex_kernel(nombre);
        free(nombre);
        if (mutex == NULL)
        {
            log_warning(logger, "Error creando mutex");
        }
        if(buscar_cpu_por_socket(socket_cliente) == NULL){
            mover_exec_a_ready(pcb);
            finalizar_syscall_no_bloqueante();
        }else {
            enviar_proceso_a_cpu(socket_cliente, pcb);
            finalizar_syscall_no_bloqueante();
        }
        eliminar_buffer(buffer);
        break;
    }
    case MUTEX_LOCK:{
    iniciar_syscall_no_bloqueante();

    char* nombre = extraer_string_de_buffer(buffer);
    t_mutex_kernel* mutex = buscar_mutex_kernel(nombre);
    free(nombre);

    int respuesta = mutex_lock_kernel(mutex, pcb);

    if (respuesta){
        // Mutex estaba libre: se otorgó al toque, el pcb sigue en EXEC.
        // Es una no-bloqueante rápida, igual que MUTEX_CREATE/MUTEX_UNLOCK.
        if(buscar_cpu_por_socket(socket_cliente) == NULL){
            mover_exec_a_ready(pcb);
        } else {
            enviar_proceso_a_cpu(socket_cliente, pcb);
        }
    } else {
        // Mutex estaba tomado: mutex_lock_kernel YA movió el pcb a BLOCK
        // internamente (mover_exec_a_block). Es un bloqueo real,
        // liberamos la CPU normal, sin reserva.
        liberar_cpu(socket_cliente);
    }

    finalizar_syscall_no_bloqueante();
    eliminar_buffer(buffer);
    break;
    }
    case MUTEX_UNLOCK:{
        iniciar_syscall_no_bloqueante();
        char* nombre = extraer_string_de_buffer(buffer);
        t_mutex_kernel* mutex = buscar_mutex_kernel(nombre);
        free(nombre);
        mutex_unlock_kernel(mutex, pcb);
        
        if(buscar_cpu_por_socket(socket_cliente) == NULL){
            mover_exec_a_ready(pcb);
            finalizar_syscall_no_bloqueante();
        }
        else {
            enviar_proceso_a_cpu(socket_cliente, pcb);
            finalizar_syscall_no_bloqueante();
        }

        eliminar_buffer(buffer);
        break;
    }
    case MEM_ALLOC: {
        t_cpu* cpu = buscar_cpu_por_socket(socket_cliente);
        int id_segmento, tamanio;
        extraer_de_buffer(buffer, &id_segmento, sizeof(int));
        extraer_de_buffer(buffer, &tamanio, sizeof(int));
        eliminar_buffer(buffer);

        pthread_mutex_lock(&(pcb->mutex_pcb));
        pcb->esperando_memoria = true;
        pthread_mutex_unlock(&(pcb->mutex_pcb));

        // La reservamos y la "liberamos": cuenta como libre para poder
        // confirmar la compactación, pero el scheduler la salteará
        // por el flag esperando_syscall_no_bloqueante.
        reservar_cpu_para_syscall_larga(cpu, pid);

        pthread_mutex_lock(&mutex_compactacion);
        if (compactacion_activada) {
            pthread_mutex_unlock(&mutex_compactacion);
            // Ya hay compactación en curso disparada por OTRO proceso:
            // holdeamos este mem_alloc, no lo mandamos a Memoria todavía.
            t_mem_alloc_pendiente* pendiente = malloc(sizeof(t_mem_alloc_pendiente));
            pendiente->pid = pid;
            pendiente->id_segmento = id_segmento;
            pendiente->tamanio = tamanio;

            pthread_mutex_lock(&mutex_mem_allocs_holdeados);
            list_add(mem_allocs_holdeados, pendiente);
            pthread_mutex_unlock(&mutex_mem_allocs_holdeados);

            log_info(logger, "## (%d) MEM_ALLOC holdeado: compactación en curso", pid);
        break;
    }
        pthread_mutex_unlock(&mutex_compactacion);
        t_paquete* a_enviar = crear_paquete(CREAR_SEGMENTO);
        agregar_a_paquete(a_enviar, &pid, sizeof(int));
        agregar_a_paquete(a_enviar, &id_segmento, sizeof(int));
        agregar_a_paquete(a_enviar, &tamanio, sizeof(int));
        pthread_mutex_lock(&mutex_envio_kernel_memory);
        enviar_paquete(a_enviar, fd_cliente_kernel_Memory);
        pthread_mutex_unlock(&mutex_envio_kernel_memory);
        eliminar_paquete(a_enviar);
        break;
    }
    case MEM_FREE:{
        iniciar_syscall_no_bloqueante();
        t_cpu* cpu = buscar_cpu_por_socket(socket_cliente); 
        
        int id_segmento;
        extraer_de_buffer(buffer, &id_segmento, sizeof(int));
        eliminar_buffer(buffer);
        
        pthread_mutex_lock(&(pcb->mutex_pcb));
        pcb->esperando_memoria = true;
        pthread_mutex_unlock(&(pcb->mutex_pcb));

        reservar_cpu_para_syscall_larga(cpu, pid);

        t_paquete* a_enviar = crear_paquete(ELIMINAR_SEGMENTO);
        agregar_a_paquete(a_enviar, &pid, sizeof(int));
        agregar_a_paquete(a_enviar, &id_segmento, sizeof(int));

        esperar_si_compactando();
        pthread_mutex_lock(&mutex_envio_kernel_memory);
        enviar_paquete(a_enviar,fd_cliente_kernel_Memory);
        pthread_mutex_unlock(&mutex_envio_kernel_memory);

        eliminar_paquete(a_enviar);
        break;
    }
    case SLEEP:{
        int milisegundos;
        extraer_de_buffer(buffer, &milisegundos, sizeof(int));
        
        pthread_mutex_lock(&(pcb->mutex_pcb));
        pcb->milisegundos = milisegundos;
        pcb->tipo_de_io = IO_SLEEP;
        pcb->estado_de_bloqueo = BLOCK_ESPERANDO_IO;
        pthread_mutex_unlock(&(pcb->mutex_pcb));

        mover_exec_a_block(pcb);

        liberar_cpu(socket_cliente);
        eliminar_buffer(buffer);
        break;
    }
    case STDIN:{
        int cantidadBytes;
        uint32_t direccion;

        extraer_de_buffer(buffer,&direccion,sizeof(uint32_t));
        extraer_de_buffer(buffer,&cantidadBytes,sizeof(int));

        pthread_mutex_lock(&(pcb->mutex_pcb));
        pcb->cantidad_de_Bytes = cantidadBytes;
        pcb->registro_direccion_logica = direccion;
        pcb->tipo_de_io = IO_STDIN;
        pcb->estado_de_bloqueo = BLOCK_ESPERANDO_IO;
        pthread_mutex_unlock(&(pcb->mutex_pcb));

        mover_exec_a_block(pcb);

        liberar_cpu(socket_cliente);
        eliminar_buffer(buffer);
        break;
    }
    case STDOUT:{
        int cantidadBytes;
        uint32_t direccion;

        extraer_de_buffer(buffer, &direccion, sizeof(uint32_t));
        extraer_de_buffer(buffer, &cantidadBytes, sizeof(int));

        pthread_mutex_lock(&(pcb->mutex_pcb));
        pcb->cantidad_de_Bytes = cantidadBytes;
        pcb->registro_direccion_logica = direccion;
        pcb->tipo_de_io = IO_STDOUT;
        pcb->estado_de_bloqueo = BLOCK_ESPERANDO_IO;
        pthread_mutex_unlock(&(pcb->mutex_pcb));

        mover_exec_a_block(pcb);
        liberar_cpu(socket_cliente);
        eliminar_buffer(buffer);
        break;
    }
    case INIT_PROC:{
        char* path; 
        int prioridad;
        pthread_mutex_lock(&mutex_pid_counter);
        int pidNuevoProceso = pid_counter++;
        pthread_mutex_unlock(&mutex_pid_counter);

        path = extraer_string_de_buffer(buffer);
        log_info(logger, "## (%d) - Solicitó INIT_PROC: %s", pidNuevoProceso, path);
        extraer_de_buffer(buffer, &prioridad, sizeof(int));
        inicializar_creacion_de_proceso(pidNuevoProceso, prioridad, path);
        mover_exec_a_ready(pcb);
        liberar_cpu(socket_cliente);
        eliminar_buffer(buffer);
        free(path);
        break;
    }
    case EXIT:{
        mover_exec_a_exit(pcb);
        t_paquete* paquete = crear_paquete(FINALIZAR_PROCESO);
        agregar_a_paquete(paquete, &pid, sizeof(int));

        esperar_si_compactando();
        pthread_mutex_lock(&mutex_envio_kernel_memory);
        enviar_paquete(paquete, fd_cliente_kernel_Memory);
        pthread_mutex_unlock(&mutex_envio_kernel_memory);
        eliminar_paquete(paquete);
        liberar_cpu(socket_cliente);
        eliminar_buffer(buffer);
        log_info(logger, "##(%d) finalizó su ejecución con motivo de: Finalizacion_Correcta",pid);
        break;
    }
    default:
        break;
    }
}

void *atender_cliente(void* args){
    
    t_args* data = (t_args*) args;
    int socket_cliente = data->socket;
    free(args);

    while(1){
        pthread_mutex_lock(&mutex_bsod);
        if (bsod_activado){
            pthread_mutex_unlock(&mutex_bsod);
            break;}
        pthread_mutex_unlock(&mutex_bsod);

        op_code cod_op;

        if(recv(socket_cliente, &cod_op, sizeof(op_code), MSG_WAITALL) <= 0 ){
            log_warning(logger, "Un modulo se desconectó.");
            //Eliminar de la lista de io si se desconecta una io. TODO
            t_cpu* cpu = buscar_cpu_por_socket(socket_cliente);
            if (cpu != NULL)
            {    
                if (cpu->pid_ejecutando != -1)
                {
                    t_pcb * pcb = buscar_pcb_exec_por_pid(cpu->pid_ejecutando);
                    if (pcb!= NULL)
                    {
                        mover_exec_a_exit(pcb);
                        t_paquete* paquete = crear_paquete(FINALIZAR_PROCESO);
                        agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));
                        pthread_mutex_lock(&mutex_envio_kernel_memory);
                        enviar_paquete(paquete, fd_cliente_kernel_Memory);
                        pthread_mutex_unlock(&mutex_envio_kernel_memory);
                        eliminar_paquete(paquete);
                        log_error(logger, "##(%d) finalizó su ejecución con motivo de: Desconexion de cpu",pcb->pid);
                    }
                }else{
                    sem_wait(&cpus_libres);
                }
                log_error(logger, "CPU (%d) SE DESCONECTO", cpu->id_cpu);
                eliminar_cpu(cpu);
                intentar_compactar();
            }
            break;
        }

        switch (cod_op)
        {
            case HANDSHAKE_CPU:{
                handle_handshake_cpu(socket_cliente);
                break;
            }
            case HANDSHAKE_IO: {
                handle_handshake_io(socket_cliente);
                break;
            }
            case IO_FINALIZO:{
                handle_fin_io(socket_cliente);
                break;
            }
            case PROCESO_DESALOJADO:{
                handle_proceso_desalojado(socket_cliente);
                break;
            }
            case SYSCALL:{
                handle_syscall(socket_cliente);
                break;
            }
            case DESALOJO_POR_SEG_FAULT:{
                t_buffer* buffer = recibir_buffer(socket_cliente);
                int pid;
                extraer_de_buffer(buffer, &pid, sizeof(int));
                t_pcb* pcb = buscar_pcb_exec_por_pid(pid);
                mover_exec_a_exit(pcb);
                t_paquete* paquete = crear_paquete(FINALIZAR_PROCESO);
                pthread_mutex_lock(&pcb->mutex_pcb);
                agregar_a_paquete(paquete, &pid, sizeof(int));
                pthread_mutex_unlock(&pcb->mutex_pcb);
                pthread_mutex_lock(&mutex_envio_kernel_memory);
                enviar_paquete(paquete, fd_cliente_kernel_Memory);
                pthread_mutex_unlock(&mutex_envio_kernel_memory);
                eliminar_paquete(paquete);
                liberar_cpu(socket_cliente);
                log_error(logger, "##(%d) finalizó su ejecución con motivo de: SEG_FAULT",pid);
                eliminar_buffer(buffer);
                break;
            }
        default:
            log_info(logger, "op: %d", cod_op);
            log_warning(logger,"Operación desconocida");
            break;
        }
    }
    return NULL;
}

// ===================== Limpieza y utilidades =====================
void limpiar_recursos(t_config *config){
    // Cerrar conexión con Kernel Memory
    if (fd_cliente_kernel_Memory != -1){
        close(fd_cliente_kernel_Memory);
        fd_cliente_kernel_Memory = -1;
    }
    // Cerrar servidor
    if (fd_servidor_kernel != -1){
        close(fd_servidor_kernel);
        fd_servidor_kernel = -1;
    }
    // Destruir config
    if (config != NULL){
        config_destroy(config);
    }
    // Destruir logger
    if (logger != NULL){
        log_destroy(logger);
    }
}

t_config* iniciar_config(char* path_config){
    printf("Abriendo config en: %s\n", path_config);

    t_config* nuevo_config = config_create(path_config);

    if (nuevo_config == NULL)
    {
        printf("ERROR: no se pudo abrir el config\n");
        exit(EXIT_FAILURE);
    }
    return nuevo_config;
}

t_log* iniciar_logger(void){
    t_log* nuevo_logger = log_create("Kernel_Scheduler.log", "Kernel_Scheduler", true, LOG_LEVEL_INFO);
    if(nuevo_logger == NULL){
        printf("error al inicializar el logger");
        exit(EXIT_FAILURE);
    }
    return nuevo_logger;
}