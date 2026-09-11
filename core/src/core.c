#include <utils/hello.h>
#include <core.h>


// ------------------------- 
//  Variables globales
// ------------------------- 
uint32_t    core_id = 0;
t_log*      logger  = NULL;
t_config*   config  = NULL;
int         planificador = -1;
int         placa = -1;

// ------------------------- 
//  Inicializacion
// ------------------------- 

int main(int argc, char* argv[]) {
    if(argc < 3) {
        fprintf (stderr, "Uso: %s [archivo_config] [identificador] \n", argv [0]);
        return EXIT_FAILURE;
    }
    core_id = (uint32_t)atoi(argv[2]);


    // ------------------------- 
    //  Configuracion y logger
    // ------------------------- 
    config = config_create(argv[1]);
    if (!config) { 
        fprintf (stderr, "Error leyendo el config \n");
        return EXIT_FAILURE;
    }

    char* nivel = config_get_string_value(config, "LOG_LEVEL");
    if(!nivel) {
        fprintf(stderr, "Falta LOG_LEVEL en el config \n");
        return EXIT_FAILURE;
    }

    char nombre_log[64];
    snprintf (nombre_log, sizeof(nombre_log), "core_%u.log", core_id);
    logger = log_create(nombre_log, "CORE", true, log_level_from_string(config_get_string_value(config, "LOG_LEVEL")));
    log_info(logger, "## Core %u iniciando ...", core_id);

    // ------------------------- 
    //  Conexiones
    // ------------------------- 
    /*int planificador = crear_conexion(
        config_get_string_value(config, "IP_PLANIFICADOR"),
        config_get_string_value(config, "PUERTO_PLANIFICADOR"));

    handshake_cliente(planificador, CORE, logger);
    log_info(logger, "## Conectado a planificador exitosamente");

    if (planificador < 0) {
        log_error(logger, "No se pudo conectar al planificador");
    return EXIT_FAILURE;
    }*/

    int placa = crear_conexion(
        config_get_string_value(config, "IP_PLACA"),
        config_get_string_value(config, "PUERTO_PLACA"));

    handshake_cliente(placa, CORE, logger);
    log_info(logger, "## Conectado a placa exitosamente");


    t_buffer* buffer = crear_buffer(sizeof(uint32_t));
    agregar_uint32_a_buffer(buffer, core_id);
    enviar_paquete(crear_paquete(buffer, OP_OK),planificador);

    t_paquete* respuesta = recibir_paquete(planificador); 
    if (respuesta) {
        log_info(logger, "## Paquete enviado y recibido correctamente");
        destruir_paquete(respuesta);
    } else {
        log_error(logger, "## Error: No llego la respuesta Marta");
    }

  
    log_info(logger, "## Core %u CP1 completo.", core_id);
    pause();  

    // ------------------------- 
    //  Limpieza
    // ------------------------- 
        //close(planificador);
        close(placa);
        config_destroy(config);
        log_destroy(logger);

    return EXIT_SUCCESS;
}