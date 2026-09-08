#ifndef UTILS_HELLO_H_
#define UTILS_HELLO_H_

#include <stdlib.h>
#include <stdio.h>
#include <signal.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netdb.h>
#include <string.h>
#include <assert.h>
#include <commons/log.h>
#include <commons/config.h>
#include <commons/error.h>
#include <commons/string.h>
#include <commons/collections/list.h>
#include <commons/collections/queue.h>
#include <commons/collections/dictionary.h>
#include <semaphore.h>
#include <pthread.h>


typedef struct {
    uint32_t size;
    uint32_t offset;
    void* stream;
} t_buffer;

typedef struct {
    t_buffer* buffer;
} t_paquete;


int crear_conexion(char *ip, char* puerto);

int iniciar_servidor(char* puerto, t_log* logger);
int esperar_conexion(int socket_servidor, t_log* logger);

int32_t handshake_servidor(int socket_cliente, t_log* logger);
void handshake_cliente(int socket_servidor, int32_t handshake, t_log* logger);

t_paquete *crear_paquete(t_buffer *buffer, t_cod_operacion codigo_operacion);
void enviar_paquete(t_paquete *paquete, int socket_recipiente);
void destruir_paquete(t_paquete *paquete);
t_paquete *recibir_paquete(int socket_emisor);





#endif
