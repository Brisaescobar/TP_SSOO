#include <utils/hello.h>
#include "planificador.h"

int main(int argc, char* argv[]) {

if (argc != 3){
    printf("Error, cantidad de argumentos invalidos\n");
    abort();
}

char* puerto_escucha;
char* ip_placa;
char* puerto_placa;
char* ip_storage;
char* puerto_storage;
char* log_level;
char* log_level_str;


t_log* logger = NULL;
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
    log_destroy(logger);
    config_destroy(config);
    return 0;
}
