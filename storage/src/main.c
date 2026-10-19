#include <stdio.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <commons/config.h>
#include <utils/hello.h>

t_log* logger;

void* atender_cliente(void* arg) {
    int fd = *(int*) arg;
    free(arg);

    int32_t modulo = handshake_servidor(fd, logger);
    log_info(logger, "## Módulo: %s",
             modulo == PLANIFICADOR ? "PLANIFICADOR" :
             modulo == CORE         ? "CORE" :
             modulo == PLACA        ? "PLACA" : "DESCONOCIDO");

    t_paquete* p;
    while ((p = recibir_paquete(fd)) != NULL)   // todavía no hay operaciones (CP4)
        destruir_paquete(p);

    close(fd);
    return NULL;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printf("Uso: %s storage.config\n", argv[0]);
        printf("Ejemplo: ./bin/storage storage.config\n");
        return 1;
    }

    t_config* config = config_create(argv[1]);
    if (config == NULL) {
        printf("No se pudo leer el config\n");
        return 1;
    }

    logger = log_create("storage.log", "STORAGE", true,
                        log_level_from_string(config_get_string_value(config, "LOG_LEVEL")));
    log_info(logger, "Iniciando Storage...");

    char* puerto = config_get_string_value(config, "PUERTO_ESCUCHA");
    int socket_escucha = iniciar_servidor(puerto, logger);

    while (1) {
        int* fd_conexion_ptr = malloc(sizeof(int));
        *fd_conexion_ptr = esperar_conexion(socket_escucha, logger);

        pthread_t hilo;
        pthread_create(&hilo, NULL, atender_cliente, fd_conexion_ptr);
        pthread_detach(hilo);
    }
    return 0;
}
