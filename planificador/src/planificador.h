#ifndef PLANIFICADOR_H_
#define PLANIFICADOR_H_

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <semaphore.h>
#include <commons/log.h>
#include <commons/string.h>
#include <commons/config.h>
#include <readline/readline.h>
#include <commons/collections/queue.h>
#include <stdint.h>
#include <utils/hello.h>
#include <sys/socket.h>
#include <netdb.h>
#include <string.h>
#include <unistd.h>


typedef struct {
    uint32_t id;
    int fd_dispatch;
    int fd_interrupt;
    void* job_actual;
} t_core_conectado;

// Firmas
extern t_log* logger;
extern t_list* lista_cores;
extern pthread_mutex_t mutex_lista_cores;
extern sem_t sem_cores_disponibles;
int iniciar_servidor(char* puerto, t_log* logger);
int esperar_conexion(int socket_servidor, t_log* logger);
int32_t handshake_servidor(int socket_cliente, t_log* logger);
void* hilo_servidor(void* hilo);

#endif 
