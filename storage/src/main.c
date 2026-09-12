#include <stdio.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <commons/config.h>

void* atender_cliente(void* arg) {
    int fd_conexion = *(int*) arg;
    free(arg);

    int codigo_modulo;
    recv(fd_conexion, &codigo_modulo, sizeof(int), MSG_WAITALL);

    switch (codigo_modulo) {
        case 0:
            printf("## Modulo: PLANIFICADOR\n");
            break;
        case 1:
            printf("## Modulo: CORE\n");
            break;
        case 2:
            printf("## Modulo: PLACA\n");
            break;
        default:
            printf("## Modulo desconocido (codigo %d)\n", codigo_modulo);
            break;
    }

    int paquete_prueba;
    recv(fd_conexion, &paquete_prueba, sizeof(int), MSG_WAITALL);
    printf("Paquete de prueba recibido: %d\n", paquete_prueba);

    close(fd_conexion);
    return NULL;
}
int main(int argc, char* argv[]) {
        if (argc < 2) {
        printf("Uso: %s storage.config\n", argv[0]);
       printf("Ejemplo: ./bin/storage storage.config\n");
        return 1;
    }
    printf("Iniciando Storage...\n");
    t_config* config = config_create(argv[1]);
int puerto = config_get_int_value(config, "PUERTO_ESCUCHA");
    int socket_escucha = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in direccion;
    direccion.sin_family = AF_INET;
    direccion.sin_addr.s_addr = INADDR_ANY;
    direccion.sin_port = htons(puerto);

bind(socket_escucha, (struct sockaddr*)&direccion, sizeof(direccion));
    listen(socket_escucha, 10);
    printf("Storage esperando conexiones...\n");
while (1) {
    int* fd_conexion_ptr = malloc(sizeof(int));
*fd_conexion_ptr = accept(socket_escucha, NULL, NULL);

pthread_t hilo;
pthread_create(&hilo, NULL, atender_cliente, fd_conexion_ptr);
pthread_detach(hilo);
}
    return 0;
    }
