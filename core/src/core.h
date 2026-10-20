#ifndef CORE_H_
#define CORE_H_
#include <utils/hello.h>
#include <stdatomic.h>

// -------------------------------------------------------
// Variables globales 
// -------------------------------------------------------

extern uint32_t  core_id;
extern t_log*    logger_core;
extern t_config* config;

extern int planificador;
extern int placa;

extern t_contexto_job contexto_actual; 
extern int desalojar; 
extern int core_activo; 

// interrupcion
extern int hay_interrupcion;
extern uint32_t jid_interrupcion; 
extern pthread_mutex_t mutex_interrupcion;

// hilo d escucha avisa al hilo principal con los semaforors
extern sem_t sem_job; 
extern sem_t sem_respuesta_syscall; 

// respuestas 
extern int respuestas_syscall_ok;
extern uint32_t respuestas_syscall_valor;

#endif