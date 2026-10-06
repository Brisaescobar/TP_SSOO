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

extern t_contexto_job contexto_actual; //job en ejeucciuon
extern int desalojar; //1 = hay que devolver el job y cortar el ciclo
extern int core_activo; // 0= se cayo el planificador

// interrupcion
extern int hay_interrupcion;// 1= el planificador pidio desalojar el job actual
extern uint32_t jid_interrupcion; // job al que va dirigida la interrupcion
extern pthread_mutex_t mutex_interrupcion;

//hilo d escucha avisa al hilo principal con los semaforors
extern sem_t sem_job; //llego job a ejecturar
extern sem_t sem_respuesta_syscall; //lleog la rta de una syscall no ejecutante

#endif