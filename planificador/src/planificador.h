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
#include <stdbool.h>
#include <stdatomic.h>


//ALGORITMOS Y PLANIFICADOR
typedef enum {
    ALG_FIFO,
    ALG_RR,
    ALG_HRRN
} t_algoritmo;


extern t_algoritmo algoritmo_planificacion;
extern int quantum_rr;
extern int grado_multiprogramacion;
extern double estimacion_inicial;
extern double hrrn_alfa;
extern char*  path_datos;
extern int    retardo_loader;
extern char*  path_reportes;

// pedazo de memoria fisica ya traducido por el core: [DireccionFisica; Tamaño]
typedef struct {
    uint32_t dir_fisica;
    uint32_t tamanio;
} t_frag;

typedef struct {
    uint32_t dir_logica;
    uint32_t tamanio;
} t_asignacion;

typedef struct {
    uint32_t        id;
    int             fd;
    bool            libre;
    t_job*          job_actual;
    uint64_t        despachos;      // identifica cada ejecucion (para el timer de RR)
    pthread_mutex_t mutex_envio;
} t_core;

typedef struct { 
    t_core* core; 
    uint32_t jid; 
    uint64_t seq; 
} t_args_quantum;

typedef enum { 
    ST_OK, 
    ST_ERROR,
    ST_CAIDO 
} t_res_storage;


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

extern int fd_placa;
extern int fd_storage;
extern pthread_mutex_t mutex_placa;
extern pthread_mutex_t mutex_storage;
extern _Atomic uint32_t proximo_jid;

extern sem_t sem_new;     // Jobs esperando en NEW
extern sem_t sem_grado;   // cupos libres de multiprogramacion
extern sem_t sem_ready;   // Jobs disponibles en READY (lo usa el corto plazo, paso 6)

// Firmas
extern t_log* logger;
extern pthread_mutex_t mutex_lista_cores;
extern sem_t sem_cores_disponibles;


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
void* atender_core(void* arg);
void  registrar_core(int fd);


bool placa_asignar(uint32_t jid, uint32_t tamanio, uint32_t* dir_logica);
bool placa_liberar(uint32_t jid, uint32_t dir_logica);
bool placa_cargar_pagina(uint32_t jid, uint32_t pagina);
bool placa_leer(uint32_t jid, uint32_t dir_fisica, uint32_t tamanio, void* destino);
bool placa_escribir(uint32_t jid, uint32_t dir_fisica, uint32_t tamanio, void* datos);
void placa_deslockear(uint32_t jid);
void placa_finalizar_job(uint32_t jid);
bool leer_fragmentos(uint32_t jid, t_list* frags, void* destino);
bool escribir_fragmentos(uint32_t jid, t_list* frags, void* datos, uint32_t tam_datos);
extern char* storage_ip;
extern char* storage_puerto;
t_res_storage storage_guardar(const char* nombre, void* datos, uint32_t tamanio);
t_res_storage storage_cargar(const char* nombre, void** datos, uint32_t* tamanio);
t_res_storage storage_eliminar(const char* nombre);

//syscalls
void atender_syscall_no_bloqueante(t_core* core, t_job* job, const char* linea);
void atender_syscall_bloqueante(t_core* core, t_job* job, const char* linea,
                                uint32_t tamanio, t_list* frags);
void atender_page_fault(t_core* core, t_job* job, uint32_t pagina);
void desbloquear_job(t_job* job, t_list* frags);

//servicios
typedef enum { SERV_LOADER, SERV_LABELER, SERV_LOGGER } t_tipo_servicio;
void iniciar_servicios(void);
void encolar_servicio(t_tipo_servicio tipo, t_job* job, const char* nombre,
                      uint32_t tamanio, t_list* frags);

#endif 
