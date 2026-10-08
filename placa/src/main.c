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

/*----------------------------LEO LAS INSTRUCCIONES---------------------------*/
	path_instrucciones = config_get_string_value(config,"PATH_INSTRUCCIONES");
	if (config_has_property(config, "RETARDO_MEMORIA")){
		retardo_memoria = config_get_int_value(config, "RETARDO_MEMORIA");
	}
/*----------------------------LEO LAS INSTRUCCIONES---------------------------*/

/*---------------CREO EL DICCIONARIO-------------------*/
	jobs_instrucciones = dictionary_create();
/*---------------CREO EL DICCIONARIO-------------------*/

	//leer_consola(logger);

	/*----------------------SERVIDOR-MULTIHILO---------------------*/
	int socket_servidor = iniciar_servidor(puerto,logger); /*socket_servidor se queda escuchando todas las conexiones*/
	//leer_consola(logger);
	//int a= 1;
	while (1)
	{
		pthread_t atender_cliente_thread;
		int fd_new_client;

		t_args_thread* args = malloc(sizeof(t_args_thread));

		args->socket_cliente = esperar_conexion(socket_servidor, logger);
		log_info(logger, "Supongo que se conecto un cliente");
		args->logger = logger; 
		
		pthread_create(&atender_cliente_thread, NULL ,(void*) atender_cliente, args);

		pthread_detach(atender_cliente_thread);
		//a=0;
	}
	
	/*------------------FIN-DE-SERVIDOR-MULTIHILO------------------*/

	//leer_consola(logger);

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
/*-----------------FUNCIONES CP2-------------------------*/
static t_list* cargar_instrucciones(char* ruta){	/*FUNCION NO PROBADA*/
	FILE* archivo = fopen(ruta, "r");
	if (archivo == NULL) return NULL;

	t_list* lineas = list_create();
	char* linea = NULL;
	size_t capacidad = 0;
	ssize_t leidos;

	while ((leidos = getline(&linea, &capacidad, archivo)) != -1) {
		if (leidos > 0 && linea[leidos - 1] == '\n') linea[leidos - 1] = '\0';
		list_add(lineas, string_duplicate(linea));
	}

	free(linea);
	fclose(archivo);
	return lineas;
}


/* Planificador -> Placa: jid + nombre de archivo. Responde OP_OK / OP_ERROR */
static void atender_crear_job(t_paquete* paquete, int socket_cliente_local, t_log* logger){	/*FUNCION NO PROBADA*/
	uint32_t jid = leer_uint32_buffer(paquete->buffer);
	char* nombre = leer_string_buffer(paquete->buffer);

	char* ruta = string_from_format("%s/%s", path_instrucciones, nombre);
	t_list* lineas = cargar_instrucciones(ruta);

	t_cod_operacion respuesta = OP_ERROR;
	if (lineas != NULL) {
		char* clave = string_itoa(jid);
		pthread_mutex_lock(&mutex_jobs);
		dictionary_put(jobs_instrucciones, clave, lineas);
		pthread_mutex_unlock(&mutex_jobs);
		free(clave);

		log_info(logger, "## JID: %u - Job Creado", jid);
		respuesta = OP_OK;
	} else {
		log_error(logger, "## JID: %u - No se pudo abrir el archivo: %s", jid, ruta);
	}

	free(ruta);
	free(nombre);
	enviar_paquete(crear_paquete(crear_buffer(0), respuesta), socket_cliente_local);
}

/* Core -> Placa: jid + pc. Responde OP_OK + string de la instruccion */
static void atender_fetch(t_paquete* paquete, int socket_cliente_local, t_log* logger){
	uint32_t jid = leer_uint32_buffer(paquete->buffer);
	uint32_t pc  = leer_uint32_buffer(paquete->buffer);

	usleep(retardo_memoria * 1000);

	char* clave = string_itoa(jid);
	char* instruccion = NULL;
	pthread_mutex_lock(&mutex_jobs);
	t_list* lineas = dictionary_get(jobs_instrucciones, clave);
	if (lineas != NULL && pc < (uint32_t) list_size(lineas))
		instruccion = string_duplicate(list_get(lineas, pc));
	pthread_mutex_unlock(&mutex_jobs);
	free(clave);

	if (instruccion == NULL) {
		log_error(logger, "## JID: %u - No existe la instruccion %u", jid, pc);
		enviar_paquete(crear_paquete(crear_buffer(0), OP_ERROR), socket_cliente_local);
		return;
	}

	log_info(logger, "## JID: %u - Obtener instrucción: %u - Instrucción: %s", jid, pc, instruccion);

	t_buffer* buffer = crear_buffer(sizeof(uint32_t) + strlen(instruccion) + 1);
	agregar_string_a_buffer(buffer, instruccion);
	enviar_paquete(crear_paquete(buffer, OP_OK), socket_cliente_local);
	free(instruccion);
}

/*-----------------FUNCIONES CP2-------------------------*/

void* atender_cliente(void* arg){

    /*TODO aca se hace todo con el cliente, el hanshake, y lo demas*/
	t_args_thread* args = (t_args_thread*)arg;
    int socket_cliente_local = args->socket_cliente;
	t_log* logger = args->logger;
    free(args);   /*libero el parametro*/
    /*Trabajo con el local*/

	/*-----------------ATIENDO-AL-CLIENTE---------------*/
	log_info(logger, "Atiendo al cliente... *sonido de herraminetas trabajando*...");

    t_handshake handshake_recibido = (t_handshake) handshake_servidor(socket_cliente_local, logger);

	
	switch (handshake_recibido)
	{
	case PLANIFICADOR:{

		/*-------------------MANEJO-DEL-MENSAJE------------------*/
		/*char* contenido = recibir_mensaje(socket_cliente_local);

		log_info(logger, "El mensaje recibido es: %s", contenido);
		
		free(contenido);*/
		/*-------------------FIN-DE-MANEJO-DEL-MENSAJE------------------*/

		/*----------------ENVIO-DE-MENSAJE-------------*/
		/*char* mensaje = readline("Mensaje: ");

		enviar_mensaje(socket_cliente_local, mensaje);

		log_info(logger,"El mensaje: '%s' fue enviado!", mensaje);

		free(mensaje);*/
		/*----------------FIN-DE-ENVIO-DE-MENSAJE-------------*/
		log_info(logger, "## Módulo: PLANIFICADOR");

		break;
	}
	case CORE:{

		/*-------------------MANEJO-DEL-MENSAJE------------------*/
		/*char* contenido = recibir_mensaje(socket_cliente_local);

		log_info(logger, "El mensaje recibido es: %s", contenido);
		
		free(contenido);*/
		/*-------------------FIN-DE-MANEJO-DEL-MENSAJE------------------*/

		/*----------------ENVIO-DE-MENSAJE-------------*/
		/*char* mensaje = readline("Mensaje: ");

		enviar_mensaje(socket_cliente_local, mensaje);

		log_info(logger,"El mensaje: '%s' fue enviado!", mensaje);

		free(mensaje);*/
		/*----------------FIN-DE-ENVIO-DE-MENSAJE-------------*/
		log_info(logger, "## Módulo: CORE");

		break;
	}
	
	default:

		log_warning(logger, "El handshake recibido no encaja con ninguna operacion conocida!");
		log_info(logger,"Asumo que ya lo atendi"); //despues borro esto!
		return NULL;
		//break;
	}

	while (1) {
		t_paquete* paquete = recibir_paquete(socket_cliente_local);
		if (paquete == NULL) break;

		switch (paquete->codigo_operacion) {
		case OP_CREAR_JOB:
			atender_crear_job(paquete, socket_cliente_local, logger);
			break;
		case OP_FETCH_INSTRUCCION:
			atender_fetch(paquete, socket_cliente_local, logger);
			break;
		default:
			log_warning(logger, "Operacion desconocida: %d", paquete->codigo_operacion);
			break;
		}

		destruir_paquete(paquete);
	}

	/*-----------------FIN-DE-ATIENDO-AL-CLIENTE---------------*/

	close(socket_cliente_local);
	log_info(logger, "Termine de atender al cliente!");
	return NULL;
}

char* recibir_mensaje(int socket_cliente_local){
	t_paquete* paquete = recibir_paquete(socket_cliente_local);/*recivo todo el magic*/

	t_buffer* buffer = paquete->buffer;

	char* contenido = leer_string_buffer(buffer);

	destruir_paquete(paquete);/*cuando lo dejo de usar lo destruyo*/

	return contenido;
}

void enviar_mensaje(int socket_cliente_local, char* mensaje){

	uint32_t largo_texto = strlen(mensaje);

	uint32_t tamanio_total_buffer = sizeof(uint32_t) + largo_texto;

	t_buffer* buffer = crear_buffer(tamanio_total_buffer);

	agregar_string_a_buffer(buffer,mensaje);

	t_paquete* paquete = crear_paquete(buffer, OP_OK);

	enviar_paquete(paquete, socket_cliente_local);

}

