#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "journal.h"

static t_log* logger;
static char ruta_journal[512];
static uint32_t retardo_commit_ms;
static uint32_t proximo_id = 1;
static void escribir_linea(const char* linea) {
    FILE* f = fopen(ruta_journal, "a");
    if (f == NULL) return;
    fwrite(linea, 1, strlen(linea), f);
    fwrite("\n", 1, 1, f);
    fflush(f);
    fsync(fileno(f));
    fclose(f);
}
void journal_init(t_log* l, const char* path_storage, uint32_t retardo_commit) {
    logger = l;
    retardo_commit_ms = retardo_commit;
    snprintf(ruta_journal, sizeof(ruta_journal), "%sjournal.txt", path_storage);

    FILE* f = fopen(ruta_journal, "r");
    if (f == NULL) return;
    char linea[256];
    uint32_t id;
    while (fgets(linea, sizeof(linea), f) != NULL) {
        if (sscanf(linea, "RECORD_STARTED: %u", &id) == 1 && id >= proximo_id) {
            proximo_id = id + 1;
        }
    }
    fclose(f);
}
uint32_t journal_iniciar_asiento(void) {
    uint32_t id = proximo_id++;
    char linea[64];
    snprintf(linea, sizeof(linea), "RECORD_STARTED: %u", id);
    escribir_linea(linea);
    log_info(logger, "## Asiento iniciado: %u", id);
    return id;
}
void journal_modificacion(uint32_t id, const char* modificacion) {
    escribir_linea(modificacion);
    log_info(logger, "## Asiento: %u - Modificacion: %s", id, modificacion);
}
void journal_marca(uint32_t id, const char* marca) {
    char linea[64];
    if (strcmp(marca, "COMMIT") == 0) {
        usleep(retardo_commit_ms * 1000);
        snprintf(linea, sizeof(linea), "RECORD_COMMITED %u", id);
    } else {
        snprintf(linea, sizeof(linea), "RECORD_APPLIED %u", id);
    }
    escribir_linea(linea);
    log_info(logger, "## Nueva marca en asiento: %u: - %s", id, marca);
}
const char* journal_ruta(void) {
    return ruta_journal;
}
