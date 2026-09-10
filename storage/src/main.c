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

    printf("Atendiendo un cliente en un hilo nuevo\n");

    close(fd_conexion);
    return NULL;
}
int main() {
    printf("Iniciando Storage...\n");
    t_config* config = config_create("storage.config");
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
