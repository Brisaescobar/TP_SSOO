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
#include <sys/types.h>
#include<commons/log.h>
#include<commons/config.h>
#include <pthread.h>
#include<sys/types.h>
#include<netdb.h>
#include<unistd.h>
#include<sys/socket.h>
#include<string.h>

// revisar y elegir uno y listo marta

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

// -------------------------------------------------------
// Op-codes 
// -------------------------------------------------------
typedef enum {
    OP_HANDSHAKE         = 1,
    OP_OK                = 2,
    OP_ERROR             = 3,
    OP_DESPACHAR_JOB     = 10,
    OP_DEVOLVER_JOB      = 11,
    OP_INTERRUPCION      = 12,

} t_cod_operacion;

// -------------------------------------------------------
// Identificador de módulo para el handshake
// -------------------------------------------------------
typedef enum {
    CORE         = 1,
    PLANIFICADOR = 2,
    PLACA        = 3,
    STORAGE      = 4,
} t_handshake;

// -------------------------------------------------------
// Motivo de desalojo
// -------------------------------------------------------
typedef enum {
    FINALIZO        = 0,
    BLOQUEADO       = 1,
    FIN_QUANTUM     = 2,
    INTERRUPCION    = 3,
    DESCONEXION     = 4,
    PAGE_FAULT      = 5,
} t_motivo_desalojo;

// -------------------------------------------------------
// Buffer y paquete 
// -------------------------------------------------------
typedef struct {
    uint32_t size;
    uint32_t offset;
    void*    stream;
} t_buffer;

typedef struct {
    t_cod_operacion codigo_operacion;
    t_buffer*       buffer;
} t_paquete;

// -------------------------------------------------------
// Funciones de red 
// -------------------------------------------------------
int     crear_conexion(char* ip, char* puerto);
int     iniciar_servidor(char* puerto, t_log* logger);
int     esperar_conexion(int socket_servidor, t_log* logger);

int32_t handshake_servidor(int socket_cliente, t_log* logger);
void    handshake_cliente(int socket_servidor, int32_t handshake, t_log* logger);

// -------------------------------------------------------
// Funciones de buffer
// -------------------------------------------------------
t_buffer* crear_buffer(uint32_t size);
void      destruir_buffer(t_buffer* buffer);

void      agregar_a_buffer(t_buffer* buffer, void* data, uint32_t size);
void      agregar_uint32_a_buffer(t_buffer* buffer, uint32_t data);
void      agregar_uint8_a_buffer(t_buffer* buffer, uint8_t data);
void      agregar_string_a_buffer(t_buffer* buffer, char* string);

void      leer_buffer(t_buffer* buffer, void* data, uint32_t size);
uint32_t  leer_uint32_buffer(t_buffer* buffer);
uint8_t   leer_uint8_buffer(t_buffer* buffer);
char*     leer_string_buffer(t_buffer* buffer);

// -------------------------------------------------------
// Funciones de paquete 
// -------------------------------------------------------
t_paquete* crear_paquete(t_buffer* buffer, t_cod_operacion codigo_operacion);
void       enviar_paquete(t_paquete* paquete, int socket_recipiente);
void       destruir_paquete(t_paquete* paquete);
t_paquete* recibir_paquete(int socket_emisor);  // NULL = conexión cerrada

// -------------------------------------------------------
// Helpers de contexto 
// -------------------------------------------------------
void            enviar_contexto_job(int fd, t_contexto_job* ctx, t_cod_operacion op);
t_contexto_job* recibir_contexto_job(int fd);


#endif
