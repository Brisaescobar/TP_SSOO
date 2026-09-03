#include "utils.h"

int main(int argc, char* argv[]) {
	/*
    int conexion;
    char* ip;
	char* puerto;
	char* valor;
	char* path;
	*/

	/*------------------COMENTARIOS-----------------------*/
	/*PATH_INSTRUCCIONES -> ruta asi los jobs*/
	/*------------------FIN-COMENTARIOS-----------------------*/

	t_config* config = iniciar_config(ruta_config);
	t_log * logger = iniciar_log(config);

	leer_consola(logger);


	terminar_placa(config, logger);

    return 0;
}

t_config * iniciar_config(char* ruta){
	t_config* config;
	config = config_create(ruta);
	return config;
}

t_log * iniciar_log(t_config* config){
	t_log* logger;
	char* level_log = config_get_string_value(config,"LOG_LEVEL");
	t_log_level level = log_level_from_string(level_log);
	logger = log_create("placa.log","Server_placa",true, level);
	return logger;
}

void leer_consola(t_log* logger){
	char* leido;

	leido = readline(">");

	while (leido && strcmp("", leido) != 0)
	{
		log_info(logger,"%s",leido);
		free(leido);

		leido = readline(">");
	}

	free(leido);
}

void terminar_placa(t_config* config, t_log* logger){
	config_destroy(config);
	log_destroy(logger);
	//free(ruta_config);	/*esta en utils.h*/
}
