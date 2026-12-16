#include "planificador.h"

// cada conexion entrante hace su handshake en un hilo propio, asi un cliente lento
// no frena el accept() de los demas Cores.
static void* atender_conexion(void* arg) {
    int cliente_fd = *(int*) arg;
    free(arg);

    int32_t tipo_modulo = handshake_servidor(cliente_fd, logger);

    if (tipo_modulo == CORE) {
        registrar_core(cliente_fd);
    } else {
        log_warning(logger, "Módulo desconocido (FD %d)", cliente_fd);
        close(cliente_fd);
    }
    return NULL;
}

void* hilo_servidor(void* generico) {
    int servidor_fd = *(int*) generico;

    while (true) {
        int* cliente_fd = malloc(sizeof(int));
        *cliente_fd = esperar_conexion(servidor_fd, logger);

        pthread_t h;
        pthread_create(&h, NULL, atender_conexion, cliente_fd);
        pthread_detach(h);
    }
    return NULL;
}
