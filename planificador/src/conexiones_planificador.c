
#include "planificador.h"

void* hilo_servidor(void* generico) {
    int servidor_fd = *(int*) generico;

    while (true) {
        int cliente_fd = esperar_conexion(servidor_fd, logger);
        int32_t tipo_modulo = handshake_servidor(cliente_fd, logger);

        if (tipo_modulo == CORE) {
            registrar_core(cliente_fd);
        } else {
            log_warning(logger, "Módulo desconocido (FD %d)", cliente_fd);
            close(cliente_fd);
        }
    }
    return NULL;
}