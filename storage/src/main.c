#include <stdio.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <commons/config.h>
#include "filesystem.h"
#include <sys/stat.h>
#include "consola.h"
#include <commons/log.h>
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

void* aceptar_conexiones(void* arg) {
    int socket_escucha = *(int*) arg;
    while (1) {
        int* fd_conexion_ptr = malloc(sizeof(int));
        *fd_conexion_ptr = accept(socket_escucha, NULL, NULL);

        pthread_t hilo;
        pthread_create(&hilo, NULL, atender_cliente, fd_conexion_ptr);
        pthread_detach(hilo);
    }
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
    if (config == NULL) {
    printf("No se pudo abrir el config: %s\n", argv[1]);
    return 1;
}
    t_log* logger_storage = log_create("storage.log", "STORAGE", true,
        log_level_from_string(config_get_string_value(config, "LOG_LEVEL")));
    filesystem_set_logger(logger_storage);
    log_info(logger_storage, "Storage iniciado");
        filesystem_set_retardo_bloque(config_get_int_value(config, "RETARDO_ACCESO_BLOQUE"));
t_layout layout = calcular_layout(
    config_get_int_value(config, "TAM_BLOQUE"),
    config_get_int_value(config, "CANT_BLOQUES"),
    config_get_int_value(config, "BLOQUES_DIRECTORIO"));
printf("FAT: %u bloques - Directorio desde bloque %u - Datos desde bloque %u\n",
       layout.bloques_fat, layout.inicio_directorio, layout.inicio_datos);
       char* path_storage = config_get_string_value(config, "PATH_STORAGE");
mkdir(path_storage, 0755);
char ruta_volumen[256];
snprintf(ruta_volumen, sizeof(ruta_volumen), "%svolumen.fat", path_storage);

if (access(ruta_volumen, F_OK) != 0) {
    printf("No existe el volumen, formateando...\n");
    if (formatear_volumen(ruta_volumen, layout) != 0) {
        printf("Error al formatear el volumen\n");
        return 1;
    }
}
int puerto = config_get_int_value(config, "PUERTO_ESCUCHA");
    int socket_escucha = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in direccion;
    direccion.sin_family = AF_INET;
    direccion.sin_addr.s_addr = INADDR_ANY;
    direccion.sin_port = htons(puerto);

bind(socket_escucha, (struct sockaddr*)&direccion, sizeof(direccion));
    listen(socket_escucha, 10);
    printf("Storage esperando conexiones...\n");
    pthread_t hilo_accept;
    pthread_create(&hilo_accept, NULL, aceptar_conexiones, &socket_escucha);
    pthread_detach(hilo_accept);

    iniciar_consola(ruta_volumen, layout);
    return 0;
}
   
