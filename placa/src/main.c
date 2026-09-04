#include "utils.h"

int main(int argc, char* argv[]) {
  
	char* puerto;
	//char* path;

	/*------------------COMENTARIOS-----------------------*/
	/*PATH_INSTRUCCIONES -> ruta de los jobs*/
	/*------------------FIN-COMENTARIOS-----------------------*/

	if (argc <2 )
	{
		printf("Faltan argumentos: Incluir la ruta del archivo de configuracion\n");
		return EXIT_FAILURE;
	}
	
	char * ruta_config = argv[1];
	t_config* config = iniciar_config(ruta_config);
	t_log * logger = iniciar_log(config);

	puerto = config_get_string_value(config,"PUERTO_ESCUCHA");

	leer_consola(logger);

	/*----------------------SERVIDOR-MULTIHILO---------------------*/
	int socket_servidor = iniciar_servidor(puerto,logger); /*socket_servidor se queda escuchando todas las conexiones*/
	leer_consola(logger);
	int a= 1;
	while (a)
	{
		pthread_t atender_cliente_thread;
		int fd_new_client = -1;

		t_args_thread* args = malloc(sizeof(t_args_thread));

		args->socket_cliente = fd_new_client /* = esperar_cliente(socket_servidor, logger);*/;
		log_info(logger, "Supongo que se conecto un cliente");
		args->logger = logger; 
		
		pthread_create(&atender_cliente_thread, NULL ,(void*) atender_cliente, args);

		pthread_detach(atender_cliente_thread);
		a=0;
	}
	
	/*------------------FIN-DE-SERVIDOR-MULTIHILO------------------*/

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
}

void* atender_cliente(void* arg){

    /*TODO aca se hace todo con el cliente, el hanshake, y lo demas*/
	t_args_thread* args = (t_args_thread*)arg;
    int socket_cliente_local = args->socket_cliente;
	t_log* logger = args->logger;
    free(args);   /*libero el parametro*/
    /*Trabajo con el local*/

	/*-----------------ATIENDO-AL-CLIENTE---------------*/
	log_info(logger, "Atiendo al cliente... *sonido de herraminetas trabajando*...");

    //t_handshake handshake_recibido = (t_handshake) handshake_servidor(socket_cliente_local, args->logger);

	/*
	switch (handshake_recibido)
	{
	case PLANIFICADOR:
		// TODO
		break;
	case CORE:
		// TODO 
		break;
	
	default:
		// TODO
		break;
	}
	*/

	/*-----------------FIN-DE-ATIENDO-AL-CLIENTE---------------*/

	//close(socket_cliente_local);
	log_info(logger, "Termine de atender al cliente!");
	return NULL;
}

