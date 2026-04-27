#ifndef SLEEP
#define SLEEP

#include<stdio.h>
#include<stdlib.h>
#include<unistd.h>
#include<commons/log.h>

void manejar_sleep(int milisegundos, int pid, t_log* logger);

#endif