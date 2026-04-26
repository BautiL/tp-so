#ifndef STDIN
#define STDIN

#include<stdio.h>
#include<stdlib.h>
#include<commons/log.h>
#include<readline/readline.h>
#include <string.h>

char* manejar_stdin(int cantidad, int pid, t_log* logger);

#endif