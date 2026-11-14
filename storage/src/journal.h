#ifndef JOURNAL_H
#define JOURNAL_H

#include <stdint.h>
#include <commons/log.h>

void journal_init(t_log* logger, const char* path_storage, uint32_t retardo_commit);
uint32_t journal_iniciar_asiento(void);
void journal_modificacion(uint32_t id, const char* modificacion);
void journal_marca(uint32_t id, const char* marca);
const char* journal_ruta(void);
#endif
