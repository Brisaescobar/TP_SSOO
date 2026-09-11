
#include "planificador.h"

void* hilo_servidor(void* generico) {
    int servidor_fd = *(int*) generico;
    int32_t tipo_modulo;
    
    while(true) {
        int cliente_fd = esperar_conexion(servidor_fd, logger);
        tipo_modulo = handshake_servidor(cliente_fd, logger);

        if (tipo_modulo == 1) { // Dispatch
            uint32_t id_core_recibido;
            recv(cliente_fd, &id_core_recibido, sizeof(uint32_t), MSG_WAITALL);

            t_core_conectado* nuevo_core = malloc(sizeof(t_core_conectado));
            nuevo_core->id = id_core_recibido;
            nuevo_core->fd_dispatch = cliente_fd;
            nuevo_core->fd_interrupt = -1;
            nuevo_core->job_actual = NULL;
            

            log_info(logger, "## Módulo: Core %d Conectado (Dispatch)", nuevo_core->id);

        } else if (tipo_modulo == 2) { // Interrupt
            uint32_t id_core_recibido;
            recv(cliente_fd, &id_core_recibido, sizeof(uint32_t), MSG_WAITALL);

            // Logica para ver que core se conecta
            log_info(logger, "## Módulo: Core %d Conectado (Interrupt)", id_core_recibido);

        } else {
            log_warning(logger, "Módulo desconocido intentó conectarse (FD %d)", cliente_fd);
            close(cliente_fd);
        }
    }
    return NULL;
}
