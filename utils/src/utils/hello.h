#ifndef UTILS_HELLO_H_
#define UTILS_HELLO_H_

#include <stdlib.h>
#include <stdio.h>
#include<commons/log.h>
#include<commons/config.h>
#include <pthread.h>
#include<sys/types.h>
#include<netdb.h>
#include<unistd.h>
#include<sys/socket.h>
#include<string.h>



/**
* @brief Imprime un saludo por consola
* @param quien Módulo desde donde se llama a la función
* @return No devuelve nada
*/

/*
typedef struct 
{
    
}t_cod_operacion;

typedef struct {
    uint32_t size;
    uint32_t offset;
    void* stream;
} t_buffer;

typedef struct {
    t_cod_operacion codigo_operacion;
    t_buffer* buffer;
} t_paquete;*/

void saludar(char* quien);
int iniciar_servidor(char* puerto, t_log* logger);
int esperar_cliente(int socket_servidor, t_log* logger);
int32_t handshake_servidor(int socket_cliente, t_log* logger);
#endif
