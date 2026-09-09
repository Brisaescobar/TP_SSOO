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
    
}t_cod_operacion;*/

typedef struct {
    uint32_t size;
    uint32_t offset;
    void* stream;
} t_buffer;

typedef struct {
    t_buffer* buffer;
} t_paquete;

void saludar(char* quien);
/*----------------FUNCIONES-DE-INICIO-SERVIDOR----------------*/
int iniciar_servidor(char* puerto, t_log* logger);
int esperar_cliente(int socket_servidor, t_log* logger);
int32_t handshake_servidor(int socket_cliente, t_log* logger);
/*-----------FIN-DE-FUNCIONES-DE-INICIO-SERVIDOR--------------*/
/*-------------------FUNCIONES-DE-BUFFER----------------*/
t_buffer *crear_buffer(uint32_t size);
void destruir_buffer(t_buffer *buffer);
void agregar_a_buffer(t_buffer *buffer, void *data, uint32_t size);
void leer_buffer(t_buffer *buffer, void *data, uint32_t size);
char* leer_string_buffer(t_buffer *buffer);
void agregar_string_a_buffer(t_buffer *buffer, char *string);
/*-------------------FIN-DE-FUNCIONES-DE-BUFFER----------------*/
/*-------------------FUNCIONES-DE-PAQUETE----------------*/
t_paquete *crear_paquete(t_buffer *buffer/*,t_cod_operacion codigo_operacion*/);
void enviar_paquete(t_paquete *paquete, int socket_recipiente);
void destruir_paquete(t_paquete *paquete);
t_paquete *recibir_paquete(int socket_emisor);
void* serializar_paquete(t_paquete* paquete, int bytes);
/*-------------------FIN-DE-FUNCIONES-DE-PAQUETE----------------*/

#endif
