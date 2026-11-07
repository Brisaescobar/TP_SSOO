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
#include <stdint.h>

/**
* @brief Imprime un saludo por consola
* @param quien Módulo desde donde se llama a la función
* @return No devuelve nada
*/
void saludar(char* quien);

// -------------------------------------------------------
// Op-codes
// -------------------------------------------------------
typedef enum {
    OP_HANDSHAKE           = 1,
    OP_OK                  = 2,
    OP_ERROR               = 3,
    OP_DESPACHAR_JOB       = 10,
    OP_DEVOLVER_JOB        = 11,
    OP_INTERRUPCION        = 12,
    OP_CREAR_JOB           = 13,
    OP_FETCH_INSTRUCCION   = 20,
    OP_TAM_PAGINA          = 21,
    OP_OBTENER_MARCO       = 22,
    OP_PAGE_FAULT          = 23,
    OP_LEER_MEMORIA        = 24,
    OP_ESCRIBIR_MEMORIA    = 25,
    OP_DESLOCKEAR_PAGINAS  = 26,
    OP_SYSCALL             = 30,

    OP_ASIGNAR_ESPACIO     = 40,
    OP_LIBERAR_ESPACIO     = 41,
    OP_CARGAR_PAGINA       = 42,
    OP_FINALIZAR_JOB       = 43,
 
    OP_GUARDAR_CHECKPOINT  = 50,
    OP_CARGAR_CHECKPOINT   = 51,
    OP_ELIMINAR_CHECKPOINT = 52,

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
    ERROR_SYSCALL   = 6,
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
// Registros del core (necesario para contexto_job)
// -------------------------------------------------------
typedef struct {
    uint32_t pc;
    uint32_t p0, p1, p2, p3, p4, p5;
    uint32_t ax, bx, cx, dx;
    uint32_t e1, e2, e3;
} t_registros_core;

typedef struct {
    uint32_t         jid;
    t_registros_core registros;
} t_contexto_job;

typedef struct {
    t_log* logger;
    int socket_cliente;
} t_args_thread;

// -------------------------------------------------------
// Registros para el planificador (JOB)
// -------------------------------------------------------
typedef enum {
    JOB_NEW,
    JOB_READY,
    JOB_EXEC,
    JOB_BLOCKED,
    JOB_EXIT
}t_estado_job;

typedef struct {
    t_contexto_job contexto;
    t_estado_job estado;
    char* path_pseudocodigo;
    // STATS
    uint64_t ts_creacion;
    uint64_t ts_ultimo_cambio;    // cuándo entró al estado actual (ms)
    uint64_t t_acum_new;          // tiempo acumulado en NEW
    uint64_t t_acum_ready;        // tiempo acumulado en READY
    uint32_t cant_syscalls;
    uint32_t cant_page_faults;
    uint32_t cant_ready_a_exec;
    uint32_t mem_dinamica_max;

    uint32_t mem_dinamica_actual; 
    double   estimacion;          
    uint64_t ts_inicio_exec;      
    t_list*  asignaciones;        
    char*    motivo_fin;          
} t_job;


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
t_paquete* recibir_paquete(int socket_emisor);

// -------------------------------------------------------
// Helpers de contexto
// -------------------------------------------------------
void            enviar_contexto_job(int fd, t_contexto_job* ctx, t_cod_operacion op);
t_contexto_job* recibir_contexto_job(int fd);

// -------------------------------------------------------
// Misc
// -------------------------------------------------------
void saludar(char* quien);

#endif