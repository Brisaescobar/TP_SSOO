#ifndef SOLICITUDES_H
#define SOLICITUDES_H

#include <commons/log.h>
#include "filesystem.h"
#include <pthread.h>

extern pthread_mutex_t mutex_fs;
void solicitudes_init(t_log* logger, const char* ruta, t_layout layout);
void atender_planificador(int fd);

#endif
