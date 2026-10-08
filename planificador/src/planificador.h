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
#include <sys/time.h>


typedef struct {
    uint32_t id;
    int fd_dispatch;
    int fd_interrupt;
    void* job_actual;
} t_core_conectado;
//ALGORITMOS Y PLANIFICADOR
typedef enum {
    ALG_FIFO,
    ALG_RR,
    ALG_HRRN
} t_algoritmo;

typedef struct {
    int     id;
    int     fd_dispatch;     // socket por donde se manda el Job y se recibe la devolucion
    int     fd_interrupt;    // socket para interrumpir (RR), puede ser -1 por ahora...
    bool    libre;
    t_job*  job_actual;
} t_core;

extern t_algoritmo algoritmo_planificacion;
extern int quantum_rr;
extern int grado_multiprogramacion;
typedef struct {
    int         puerto_escucha;
    char*       ip_placa;
    int         puerto_placa;
    char*       ip_storage;
    int         puerto_storage;
    char*       log_level;
    t_algoritmo algoritmo;
    int         rr_quantum;
    int         estimacion_inicial;
    double      hrrn_alfa;
    int         grado_multiprogramacion;
    char*       path_datos;
    int         retardo_loader;
    char*       path_reportes;
} t_config_planificador;

extern t_config_planificador cfg;

// COLAS POR ESTADO
extern t_queue* cola_new;        // FIFO hacia READY
extern t_list*  lista_ready;     // lista: HRRN necesita recorrerla y elegir al mejor
extern t_list*  lista_exec;      // lista: puede haber un Job por Core ejecutando
extern t_list*  lista_blocked;   // lista: salen por evento, no por orden de llegada

//CORES CONECTADOS
extern t_list*  lista_cores;

//MUTEX POR COLAS Y LISTAS
extern pthread_mutex_t mutex_new;
extern pthread_mutex_t mutex_ready;
extern pthread_mutex_t mutex_exec;
extern pthread_mutex_t mutex_blocked;

extern sem_t sem_ready;

extern int fd_placa;
extern int fd_storage;

extern sem_t sem_new;     // Jobs esperando en NEW
extern sem_t sem_grado;   // cupos libres de multiprogramación
extern sem_t sem_ready;   // Jobs disponibles en READY (lo usa el corto plazo, paso 6)

// Firmas
extern t_log* logger;
extern t_list* lista_cores;
extern pthread_mutex_t mutex_lista_cores;
extern sem_t sem_cores_disponibles;
int iniciar_servidor(char* puerto, t_log* logger);
int esperar_conexion(int socket_servidor, t_log* logger);
int32_t handshake_servidor(int socket_cliente, t_log* logger);
void* hilo_servidor(void* hilo);
void inicializar_colas(void);
void destruir_colas(void);
const char* estado_a_string(t_estado_job e);
t_job* crear_job(uint32_t jid, const char* path_pseudocodigo);
void cambiar_estado(t_job* job, t_estado_job nuevo);
void finalizar_job(t_job* job, const char* motivo);
void* planificador_largo_plazo(void* arg);
void* planificador_corto_plazo(void* arg);
void  liberar_core(t_core* core);


#endif 