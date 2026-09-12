#include <utils/hello.h>
#include "planificador.h"

t_log* logger = NULL;
t_list* lista_cores;
pthread_mutex_t mutex_lista_cores;
sem_t sem_cores_disponibles;

int main(int argc, char* argv[]) {

if (argc != 3){
    printf("Error, cantidad de argumentos invalidos");
    abort();
}

char* puerto_escucha;
char* ip_placa;
char* puerto_placa;
char* ip_storage;
char* puerto_storage;
char* log_level_str;

//Inicializar listas y sincronización
lista_cores = list_create();
pthread_mutex_init(&mutex_lista_cores, NULL);    
sem_init(&sem_cores_disponibles, 0, 0);

t_config* config = config_create(argv[1]);


if (config != NULL &&
        config_has_property(config, "PUERTO_ESCUCHA") &&
        config_has_property(config, "IP_PLACA") &&
        config_has_property(config, "PUERTO_PLACA") &&
        config_has_property(config, "IP_STORAGE") &&
        config_has_property(config, "PUERTO_STORAGE") &&
        config_has_property(config, "LOG_LEVEL")) 
    {
        puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");
        ip_placa       = config_get_string_value(config, "IP_PLACA");
        puerto_placa   = config_get_string_value(config, "PUERTO_PLACA");
        ip_storage     = config_get_string_value(config, "IP_STORAGE");
        puerto_storage = config_get_string_value(config, "PUERTO_STORAGE");
        log_level_str  = config_get_string_value(config, "LOG_LEVEL");

    
        t_log_level nivel = log_level_from_string(log_level_str);
        logger = log_create("planificador.log", "PLANIFICADOR", true, nivel);
        
        if (logger == NULL) {
            printf("Error al iniciar logger");
            config_destroy(config);
            abort();
        }

        log_info(logger, "Planificador iniciado correctamente");
    } else {
        printf("Error: No se pudo cargar el archivo .config");
        if (config != NULL) config_destroy(config);
        abort();
    }

    // Conexion a la placa (Como cliente)
    int fd_placa = crear_conexion(ip_placa, puerto_placa);
    if (fd_placa != -1) {
        // Asumiendo que el ID del Planificador sea 0 
        handshake_cliente(fd_placa, PLANIFICADOR, logger); 
        log_info(logger, "Conectado a la Placa exitosamente");
    } else {
        log_error(logger, "Error al conectar con la Placa. Verifique que el módulo esté corriendo.");
        abort();
    }

    // Conexion al storage (Como cliente)
    int fd_storage = crear_conexion(ip_storage, puerto_storage);
    if (fd_storage != -1) {
        handshake_cliente(fd_storage, PLANIFICADOR, logger);
        log_info(logger, "Conectado al Storage exitosamente");
    } else {
        log_error(logger, "Error al conectar con el Storage. Verifique que el módulo esté corriendo.");
    }

    // iniciar el servidor del planificador para escuchar a los cores (Como servidor)
    int fd_servidor = iniciar_servidor(puerto_escucha, logger);
    //t_handshake handshake_recibido = (t_handshake) handshake_servidor(socket_cliente_local, logger);
    // hilo servidor para aceptar cores concurrentemente
    pthread_t thread_servidor;
    pthread_create(&thread_servidor, NULL, hilo_servidor, &fd_servidor);
    
    // join para que el hilo principal espere al hilo servidor (que corre while(true))
    pthread_join(thread_servidor, NULL);


    log_destroy(logger);
    config_destroy(config);
    return 0;
}