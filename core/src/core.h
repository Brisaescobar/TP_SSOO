#ifndef CORE_H_
#define CORE_H_
#include <utils/hello.h>
#include <stdatomic.h>

// -------------------------------------------------------
// Variables globales 
// -------------------------------------------------------

extern uint32_t  core_id;
extern t_log*    logger;
extern t_config* config;

extern int planificador;
extern int placa;

#endif