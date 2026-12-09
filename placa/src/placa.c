#include "placa.h"

// ----------------------------------------------------
// 1. VARIABLES GLOBALES DE LA PLACA
// ----------------------------------------------------
void* memoria_usuario = NULL;
t_marco* tabla_marcos = NULL;
uint32_t cant_marcos = 0;
t_list* lista_tablas_de_paginas = NULL;
char* path_instrucciones = NULL;

FILE* archivo_offload = NULL;
bool* tabla_bloques_offload = NULL; //Bit array map
uint32_t cant_bloques_offload = 0; //tamBloque = tamPagina, cantidad de bloques que puede almacenar el offload
pthread_mutex_t mutex_offload = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_memoria = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_jobs = PTHREAD_MUTEX_INITIALIZER;

// ----------------------------------------------------
// 2. VARIABLES PRIVADAS DE CONFIGURACIÓN
// ----------------------------------------------------
static uint32_t tam_memoria_global = 0;
static uint32_t tam_pagina_global = 0;
static uint32_t tam_offload_global = 0;
static uint32_t retardo_memoria_global = 0;
static uint32_t retardo_offload_global = 0;
static char* algoritmo_reemplazo_global = NULL;

static uint64_t contador_accesos_lru = 0;
static uint32_t puntero_clock = 0; // Puntero circular para CLOCK-M

t_dictionary*   jobs_instrucciones;

int main(int argc, char* argv[]) {
  
	char* puerto;

	/*------------------COMENTARIOS-----------------------*/
	/*PATH_INSTRUCCIONES -> ruta de los jobs*/
	/*------------------FIN-COMENTARIOS-----------------------*/

	if (argc <2 )
	{
		printf("Faltan argumentos: Incluir la ruta del archivo de configuracion\n");
		printf("De esta forma -> ./bin/placa src/configuracion.config (copiar y pegar)\n");
		return EXIT_FAILURE;
	}
	
	char * ruta_config = argv[1];
	t_config* config = iniciar_config(ruta_config);
	t_log * logger = iniciar_log(config);

	puerto = config_get_string_value(config,"PUERTO_ESCUCHA");

/*----------------------------LEO LAS INSTRUCCIONES---------------------------*/
	path_instrucciones = config_get_string_value(config,"PATH_INSTRUCCIONES");
	/*if (config_has_property(config, "RETARDO_MEMORIA")){
		retardo_memoria = config_get_int_value(config, "RETARDO_MEMORIA");
	}*/
/*----------------------------LEO LAS INSTRUCCIONES---------------------------*/

/*-----------------------INICIALIZO-MEMORIA--------------------------*/
	iniciar_memoria(config, logger);

/*-----------------------INICIALIZO-MEMORIA--------------------------*/

/*---------------CREO EL DICCIONARIO-------------------*/
	jobs_instrucciones = dictionary_create();
/*---------------CREO EL DICCIONARIO-------------------*/

    //LANZAR HILO DE CONSOLA INTERACTIVA
    pthread_t thread_consola;
    pthread_create(&thread_consola, NULL, hilo_consola_interactiva, (void*)logger);
    pthread_detach(thread_consola);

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
/*-------------------FUNCIONES-DE-INICIALIZACION-------------------------*/
t_config * iniciar_config(char* ruta){  //bien
	t_config* config;
	config = config_create(ruta);
	return config;
}

t_log * iniciar_log(t_config* config){  //bien
	t_log* logger;
	char* level_log = config_get_string_value(config,"LOG_LEVEL");
	t_log_level level = log_level_from_string(level_log);
	logger = log_create("placa.log","Server_placa",true, level);
	return logger;
}

void leer_consola(t_log* logger){   //bien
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


//inicializo marcos de la ram
void crear_e_inicializar_tabla_de_marcos(t_log* logger){    //bien
	cant_marcos = tam_memoria_global / tam_pagina_global; //paso por referencia la cantidad de marcos
	log_info(logger, "Cantidad de Marcos: %d", cant_marcos);

	tabla_marcos = malloc(cant_marcos * sizeof(t_marco)); //contiene X marcos cada uno de tamaño t_marco

	for (int i = 0; i < cant_marcos; i++) //Inicializo todo el array
	{
		tabla_marcos[i].jid_duenio = 0;
		tabla_marcos[i].nro_marco = i;
		tabla_marcos[i].nro_pagina_del_duenio = 0;
		tabla_marcos[i].ocupado = false;
	}

	log_info(logger, "Tabla de Marcos creada e Iniciaizada!");
	
}

void iniciar_memoria(t_config* config, t_log* logger) { //bien

    tam_memoria_global = config_get_int_value(config, "TAM_MEMORIA");
    tam_pagina_global = config_get_int_value(config, "TAM_PAGINA");
    tam_offload_global = config_get_int_value(config, "TAM_OFFLOAD");
    retardo_memoria_global = config_get_int_value(config, "RETARDO_MEMORIA");
    retardo_offload_global = config_get_int_value(config, "RETARDO_OFFLOAD");
    algoritmo_reemplazo_global = string_duplicate(config_get_string_value(config, "ALGORITMO_REEMPLAZO"));

	log_info(logger, "Parametros de memoria y offload Obtenidos!");

    //Reservo memoria y la inicializo en 0
    memoria_usuario = malloc(tam_memoria_global); //memoria de datos del sistema RAM
    memset(memoria_usuario, 0, tam_memoria_global);

    //Creo la tabla de marcos y inicializo cada marco/frame
	crear_e_inicializar_tabla_de_marcos(logger);

    //Crear lista de tablas de paginas
    lista_tablas_de_paginas = list_create();

	//Mapa de Bloques de Offload
    cant_bloques_offload = tam_offload_global / tam_pagina_global;
    tabla_bloques_offload = malloc(sizeof(bool) * cant_bloques_offload);
    for (uint32_t i = 0; i < cant_bloques_offload; i++) {	//inicializo el BitArray en falso
        tabla_bloques_offload[i] = false; // Libre
    }

    char* path_offload = config_get_string_value(config, "PATH_OFFLOAD");	//Creo el archivo offload en el path de configuracion
    archivo_offload = fopen(path_offload, "w+b"); // Crear / abrir binario
    if (!archivo_offload) {
        log_error(logger, "Error al abrir el archivo Offload, revisar path!");
        exit(EXIT_FAILURE);
    }

	log_info(logger, "Memoria de Datos (%u bytes) y Offload (%u bytes) inicializados correctamente",
		tam_memoria_global, tam_offload_global);
}

/*-------------------FIN-FUNCIONES-DE-INICIALIZACION-------------------------*/

/*----------------------MANEJO-DE-OFFLOAD--------------------*/
static int32_t reservar_bloque_offload(void) {  //bien
    for (uint32_t i = 0; i < cant_bloques_offload; i++) {
        if (!tabla_bloques_offload[i]) {
            tabla_bloques_offload[i] = true;
            return i * tam_pagina_global; // Offset dentro de offload.dat
        }
    }
    return -1; // Offload lleno
}

static void liberar_bloque_offload(uint32_t posicion_offload) { //bien
    uint32_t nro_bloque = posicion_offload / tam_pagina_global;
    if (nro_bloque < cant_bloques_offload) { //si la direccion no esta fuera del offload, lo marco como libre
        tabla_bloques_offload[nro_bloque] = false;
    }
}

static uint32_t contar_bloques_libres_offload(void) {   //bien
    uint32_t libres = 0;
    for (uint32_t i = 0; i < cant_bloques_offload; i++) {
        if (!tabla_bloques_offload[i]) libres++;
    }
    return libres;
}

/*----------------------FIN-MANEJO-DE-OFFLOAD--------------------*/

/*-----------------------MANEJO-DE-JOBS--------------------------*/
void crear_tabla_paginas_job(uint32_t jid, char* ruta_pseudocodigo, t_log* logger) {	
    pthread_mutex_lock(&mutex_memoria);

    t_tabla_paginas* nueva_tabla = malloc(sizeof(t_tabla_paginas));
    nueva_tabla->jid = jid;
    nueva_tabla->paginas = list_create(); // Arranca vacía (paginación bajo demanda)
    nueva_tabla->path_pseudocodigo = string_duplicate(ruta_pseudocodigo);

    list_add(lista_tablas_de_paginas, nueva_tabla); 

	log_info(logger, "Se creo la tabla de paginas del JOB: %u y se añadio a la lista de tablas de paginas", jid);

    pthread_mutex_unlock(&mutex_memoria);
}

t_tabla_paginas* buscar_tabla_job(uint32_t jid) {
    for (int i = 0; i < list_size(lista_tablas_de_paginas); i++) {
        t_tabla_paginas* tabla = list_get(lista_tablas_de_paginas, i);
        if (tabla->jid == jid) return tabla;
    }
    return NULL;
}

//ALLOC: Asignación de espacio y reserva en Offload
int32_t asignar_espacio_job(uint32_t jid, uint32_t tam_bytes, t_log* logger) {  //bien
    pthread_mutex_lock(&mutex_memoria);

    t_tabla_paginas* tabla = buscar_tabla_job(jid);
    if (!tabla) {
        pthread_mutex_unlock(&mutex_memoria);
        log_error(logger, "## JID: %u - No se encontró la tabla de páginas", jid);
        return -1;
    }

    uint32_t cant_paginas_nuevas = (uint32_t)ceil((double)tam_bytes / tam_pagina_global);

    pthread_mutex_lock(&mutex_offload);
    if (contar_bloques_libres_offload() < cant_paginas_nuevas) {
        pthread_mutex_unlock(&mutex_offload);
        pthread_mutex_unlock(&mutex_memoria);
        log_error(logger, "## JID: %u - Espacio insuficiente en Offload para asignar %u bytes", jid, tam_bytes);
        return -1;
    }

    uint32_t paginas_actuales = list_size(tabla->paginas);
    uint32_t dir_logica_inicio = paginas_actuales * tam_pagina_global;

    for (uint32_t i = 0; i < cant_paginas_nuevas; i++) {
        int32_t pos_offload = reservar_bloque_offload();

        t_pagina_entry* page = malloc(sizeof(t_pagina_entry));
        page->nro_pagina = paginas_actuales + i;
        page->nro_marco = 0;
        page->presente = false;  // Paginación bajo demanda: no está en RAM
        page->lockeada = false;
        page->uso = false;
        page->modificado = false;
        page->posicion_offload = (uint32_t)pos_offload; // Posición en Offload
        /*(paginas_actuales + i) * tam_pagina_global;*/
        page->ultimo_acceso = 0;
        list_add(tabla->paginas, page);
    }
    pthread_mutex_unlock(&mutex_offload);

    log_info(logger, "## JID: %u - Asignación - Dirección Lógica: %u - Tamaño: %u", 
             jid, dir_logica_inicio, tam_bytes);

    pthread_mutex_unlock(&mutex_memoria);
    return dir_logica_inicio;
}

bool liberar_espacio_job(uint32_t jid, uint32_t dir_logica, t_log* logger) {    //bien
    pthread_mutex_lock(&mutex_memoria);

    t_tabla_paginas* tabla = buscar_tabla_job(jid);
    if (!tabla) {
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }

    uint32_t nro_pagina_inicio = dir_logica / tam_pagina_global;
    if (nro_pagina_inicio >= list_size(tabla->paginas)) {
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }

    pthread_mutex_lock(&mutex_offload);
    uint32_t paginas_eliminadas = 0;
    while (list_size(tabla->paginas) > nro_pagina_inicio) {
        t_pagina_entry* page = list_remove(tabla->paginas, nro_pagina_inicio);
        if (page->presente) {
            tabla_marcos[page->nro_marco].ocupado = false;
        }
        liberar_bloque_offload(page->posicion_offload);
        free(page);
        paginas_eliminadas++;
    }
    pthread_mutex_unlock(&mutex_offload);

    uint32_t tam_liberado = paginas_eliminadas * tam_pagina_global;
    log_info(logger, "## JID: %u - Liberación - Dirección Lógica: %u - Tamaño: %u", 
             jid, dir_logica, tam_liberado);
    pthread_mutex_unlock(&mutex_memoria);

    return true;
}

//OPERACION SOLICITADA POR EL CORE
int32_t obtener_marco_pagina(uint32_t jid, uint32_t nro_pagina, bool* es_page_fault, t_log* logger) {   //bien
    pthread_mutex_lock(&mutex_memoria);

    t_tabla_paginas* tabla = buscar_tabla_job(jid);
    if (!tabla || nro_pagina >= list_size(tabla->paginas)) { //por si la pagina no existe o no se encontro la tabla de ese jid
        pthread_mutex_unlock(&mutex_memoria);
        *es_page_fault = false; //no es un page fault sino que ni esta en el offload

		log_error(logger, "No se encontro la tabla del jid: %u o el nro de pagina: %u no esxiste", jid, nro_pagina);

        return -1; //error nro de pagina invalido o no existe el jid
    }

    t_pagina_entry* page = list_get(tabla->paginas, nro_pagina);

    if (page->presente) {
        page->lockeada = true; //Pagina Lockeada 
        page->uso = true;
        page->ultimo_acceso = ++contador_accesos_lru; //importante para poder aplicar los algoritmos
        *es_page_fault = false;
        pthread_mutex_unlock(&mutex_memoria);
        return page->nro_marco;
    } else {
        *es_page_fault = true; //Notificar Page Fault al Core
        pthread_mutex_unlock(&mutex_memoria);
        return -1;
    }
}

/*-----------------------FIN-MANEJO-DE-JOBS--------------------------*/


/*-----------------------ALGORITMOS-DE-REEMPLAZO------------------------*/


t_pagina_entry* obtener_pagina_de_marco(uint32_t i) {   //bien
    if (!tabla_marcos[i].ocupado) return NULL;

    t_tabla_paginas* tabla = buscar_tabla_job(tabla_marcos[i].jid_duenio);
    if (!tabla) return NULL;

    uint32_t nro_pag = tabla_marcos[i].nro_pagina_del_duenio;
    if (nro_pag >= list_size(tabla->paginas)) return NULL;

    return list_get(tabla->paginas, nro_pag);
}

/*static t_pagina_entry* seleccionar_victima_lru(uint32_t* marco_victima, uint32_t* jid_victima) {
    t_pagina_entry* victima = NULL;
    uint64_t menor_acceso = UINT64_MAX;

    for (uint32_t i = 0; i < cant_marcos; i++) {
        if (tabla_marcos[i].ocupado) {
            uint32_t jid = tabla_marcos[i].jid_duenio;
            uint32_t nro_pag = tabla_marcos[i].nro_pagina_del_duenio;

            t_tabla_paginas* tabla = buscar_tabla_job(jid);
            if (tabla && nro_pag < list_size(tabla->paginas)) {
                t_pagina_entry* page = list_get(tabla->paginas, nro_pag);
                if (page->presente && !page->lockeada) { // Ignorar lockeadas
                    if (page->ultimo_acceso < menor_acceso) {
                        menor_acceso = page->ultimo_acceso;
                        victima = page;
                        *marco_victima = i;
                        *jid_victima = jid;
                    }
                }
            }
        }
    }
    return victima;
}*/

static t_pagina_entry* seleccionar_victima_lru(uint32_t* marco_victima, uint32_t* jid_victima) {    //bien
    t_pagina_entry* victima = NULL;
    uint64_t menor_acceso = UINT64_MAX; // Guardará el 'ultimo_acceso' más bajo encontrado

    for (uint32_t i = 0; i < cant_marcos; i++) {
        t_pagina_entry* page = obtener_pagina_de_marco(i);

        // Si el marco está libre o la página está lockeada, la ignoramos
        if (!page || page->lockeada) {
            continue;
        }

        // Nos quedamos con la página que tenga el ultimo_acceso más bajo
        if (page->ultimo_acceso < menor_acceso) {
            menor_acceso = page->ultimo_acceso;
            victima = page;
            *marco_victima = i;
            *jid_victima = tabla_marcos[i].jid_duenio;
        }
    }

    return victima;
}


static t_pagina_entry* seleccionar_victima_clock_m(uint32_t* marco_victima, uint32_t* jid_victima) {    //bien
    uint32_t iteraciones = 0;

    while (iteraciones < 4) {
        for (uint32_t i = 0; i < cant_marcos; i++) {
            // Calculamos la posición del puntero
            uint32_t idx = (puntero_clock + i) % cant_marcos;
            
            t_pagina_entry* page = obtener_pagina_de_marco(idx);

            //Si la pagina esta lockeada o es NULL  
            if (!page || page->lockeada) {
                continue;
            }

            //Paso 1: Buscar (U=0, M=0)
            if (iteraciones == 0 && !page->uso && !page->modificado) {
                puntero_clock = (idx + 1) % cant_marcos; //Muevo el puntero
                *marco_victima = idx;
                *jid_victima = tabla_marcos[idx].jid_duenio;
                return page;
            }

            //Paso 2: Buscar (U=0, M=1) y cambio U=0
            if (iteraciones == 1) {
                if (!page->uso && page->modificado) {
                    puntero_clock = (idx + 1) % cant_marcos;
                    *marco_victima = idx;
                    *jid_victima = tabla_marcos[idx].jid_duenio;
                    return page;
                }
                page->uso = false; //Resetear Bit de Uso U = 0
            }

            //Paso 3: Buscar (U=0, M=0) tras haber reseteado los bits U
            if (iteraciones == 2 && !page->uso && !page->modificado) {
                puntero_clock = (idx + 1) % cant_marcos;
                *marco_victima = idx;
                *jid_victima = tabla_marcos[idx].jid_duenio;
                return page;
            }

            //Paso 4: Buscar (U=0, M=1)
            if (iteraciones == 3 && !page->uso && page->modificado) {
                puntero_clock = (idx + 1) % cant_marcos;
                *marco_victima = idx;
                *jid_victima = tabla_marcos[idx].jid_duenio;
                return page;
            }
        }
        iteraciones++;
    }

    return NULL; //Cunado ninguna página era elegible (todas lockeadas)
}

/*-----------------------ALGORITMOS-DE-REEMPLAZO------------------------*/

/*----------------------------CARGAR-PAGINA-RAM---------------------------*/

bool cargar_pagina_a_ram(uint32_t jid, uint32_t nro_pagina, t_log* logger) {    //bien
    pthread_mutex_lock(&mutex_memoria);

    t_tabla_paginas* tabla = buscar_tabla_job(jid);
    if (!tabla || nro_pagina >= list_size(tabla->paginas)) {
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }

    t_pagina_entry* page_target = list_get(tabla->paginas, nro_pagina);

    //1. Buscar Marco Libre en RAM
    int32_t marco_libre = -1;
    for (uint32_t i = 0; i < cant_marcos; i++) {
        if (!tabla_marcos[i].ocupado) {
            marco_libre = i;
            break;
        }
    }

    //2. Si no hay marcos libres, ejecutar Reemplazo de Página
    if (marco_libre == -1) {
        uint32_t marco_v = 0;
        uint32_t jid_v = 0;
        t_pagina_entry* victima = NULL;

        if (strcmp(algoritmo_reemplazo_global, "LRU") == 0) {
            victima = seleccionar_victima_lru(&marco_v, &jid_v);
        } else {
            victima = seleccionar_victima_clock_m(&marco_v, &jid_v);
        }

        if (!victima) {
            log_error(logger, "## Error: No hay marcos elegibles para reemplazo (todos lockeados)");
            pthread_mutex_unlock(&mutex_memoria);
            return false;
        }

        log_info(logger, "## Reemplazo - Marco: %u - JID Víctima: %u - Página Víctima: %u", 
                 marco_v, jid_v, victima->nro_pagina);

        //Si la página víctima está modificada (M=1), bajarla al Offload
        if(victima->modificado){
            pthread_mutex_lock(&mutex_offload);
            usleep(retardo_offload_global * 1000);
            fseek(archivo_offload, victima->posicion_offload, SEEK_SET);
            fwrite((char*)memoria_usuario + (marco_v * tam_pagina_global), tam_pagina_global, 1, archivo_offload);
		    //la pagina se encuentra en esta direccion: (char*)memoria_usuario + (marco_v * tam_pagina_global) -> cargo al offload
            fflush(archivo_offload);
            pthread_mutex_unlock(&mutex_offload);

            log_info(logger, "## JID: %u - Bajada al Offload - Página: %u", jid_v, victima->nro_pagina);
        }
                 
        victima->presente = false;
        victima->modificado = false;
        victima->lockeada = false;
        
        marco_libre = marco_v;
    }

    //3. Subir la página requerida desde el Offload a la RAM
    pthread_mutex_lock(&mutex_offload);
    usleep(retardo_offload_global * 1000);
    fseek(archivo_offload, page_target->posicion_offload, SEEK_SET);
    fread((char*)memoria_usuario + (marco_libre * tam_pagina_global), tam_pagina_global, 1, archivo_offload);
	//aca: (char*)memoria_usuario + (marco_v * tam_pagina_global) se almacenan los datos leidos del offload
    pthread_mutex_unlock(&mutex_offload);

    //4. Actualizar estructuras
    page_target->presente = true;
    page_target->nro_marco = marco_libre;
    page_target->lockeada = true;
    page_target->uso = true;
    page_target->modificado = false;
    page_target->ultimo_acceso = ++contador_accesos_lru;

    tabla_marcos[marco_libre].ocupado = true;
    tabla_marcos[marco_libre].jid_duenio = jid;
    tabla_marcos[marco_libre].nro_pagina_del_duenio = nro_pagina;

    log_info(logger, "## JID: %u - Subida a Memoria - Página: %u - Marco: %u", 
             jid, nro_pagina, marco_libre);

    pthread_mutex_unlock(&mutex_memoria);
    return true;
}

/*----------------------------FIN-CARGAR-PAGINA-RAM---------------------------*/

void deslockear_paginas_job(uint32_t jid, t_log* logger) {  //bien
    pthread_mutex_lock(&mutex_memoria);

    t_tabla_paginas* tabla = buscar_tabla_job(jid);
    if (tabla) {
        for (int i = 0; i < list_size(tabla->paginas); i++) {
            t_pagina_entry* page = list_get(tabla->paginas, i);
            page->lockeada = false;
        }
        log_info(logger, "## JID: %u - Deslockeo de páginas", jid);
    }

    pthread_mutex_unlock(&mutex_memoria);
}


void finalizar_job_memoria(uint32_t jid, t_log* logger) {   //bien
    pthread_mutex_lock(&mutex_memoria);

    for (int i = 0; i < list_size(lista_tablas_de_paginas); i++) {
        t_tabla_paginas* tabla = list_get(lista_tablas_de_paginas, i);
        if (tabla->jid == jid) {
            pthread_mutex_lock(&mutex_offload);
            for (int j = 0; j < list_size(tabla->paginas); j++) {
                t_pagina_entry* page = list_get(tabla->paginas, j);
                if (page->presente) {
                    tabla_marcos[page->nro_marco].ocupado = false;
                }
                liberar_bloque_offload(page->posicion_offload);
                free(page);
            }
            pthread_mutex_unlock(&mutex_offload);

            list_destroy(tabla->paginas);
            free(tabla->path_pseudocodigo);
            list_remove(lista_tablas_de_paginas, i);
            free(tabla);

            log_info(logger, "## JID: %u - Finalización de Job y estructuras liberadas", jid);
            break;
        }
    }

    pthread_mutex_unlock(&mutex_memoria);
}


bool leer_memoria_usuario(uint32_t dir_fisica, uint32_t tam, void* destino, t_log* logger) {    //bien
    pthread_mutex_lock(&mutex_memoria);
    if (dir_fisica + tam > tam_memoria_global) {
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }
    usleep(retardo_memoria_global * 1000);
    memcpy(destino, (char*)memoria_usuario + dir_fisica, tam);
    pthread_mutex_unlock(&mutex_memoria);
    return true;
}


bool escribir_memoria_usuario(uint32_t dir_fisica, uint32_t tam, void* origen, t_log* logger) {
    pthread_mutex_lock(&mutex_memoria);
    if (dir_fisica + tam > tam_memoria_global) {
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }
    usleep(retardo_memoria_global * 1000);
    memcpy((char*)memoria_usuario + dir_fisica, origen, tam);

    uint32_t nro_marco = dir_fisica / tam_pagina_global;
    if (nro_marco < cant_marcos && tabla_marcos[nro_marco].ocupado) {
        t_tabla_paginas* tabla = buscar_tabla_job(tabla_marcos[nro_marco].jid_duenio);
        if (tabla && tabla_marcos[nro_marco].nro_pagina_del_duenio < list_size(tabla->paginas)) {
            t_pagina_entry* page = list_get(tabla->paginas, tabla_marcos[nro_marco].nro_pagina_del_duenio);
            if (page) {
                page->modificado = true;
                page->uso = true;
                page->ultimo_acceso = ++contador_accesos_lru;
            }
        }
    }

    pthread_mutex_unlock(&mutex_memoria);
    return true;
}


void terminar_placa(t_config* config, t_log* logger) {
    if (archivo_offload) fclose(archivo_offload);
    if (memoria_usuario) free(memoria_usuario);
    if (tabla_marcos) free(tabla_marcos);
    if (tabla_bloques_offload) free(tabla_bloques_offload);
    if (algoritmo_reemplazo_global) free(algoritmo_reemplazo_global);
    config_destroy(config);
    log_destroy(logger);
}


/*-----------------FUNCIONES CP2-------------------------*/
static t_list* cargar_instrucciones(char* ruta){    //bien
	FILE* archivo = fopen(ruta, "r");
	if (archivo == NULL) return NULL;

	t_list* lineas = list_create();
	char* linea = NULL;
	size_t capacidad = 0;
	ssize_t leidos;

	while ((leidos = getline(&linea, &capacidad, archivo)) != -1) {
		if (leidos > 0 && linea[leidos - 1] == '\n') linea[leidos - 1] = '\0'; //cambio el '\n' por el '\0'
		list_add(lineas, string_duplicate(linea)); //voy añadiendo las lineas a la lista
	}

	free(linea);
	fclose(archivo);
	return lineas; // devuelvo la lista con las lineas
}


/* Planificador -> Placa: jid + nombre de archivo. Responde OP_OK / OP_ERROR */
static void atender_crear_job(t_paquete* paquete, int socket_cliente_local, t_log* logger){	//bien
	uint32_t jid = leer_uint32_buffer(paquete->buffer);
	char* nombre = leer_string_buffer(paquete->buffer);

	char* ruta = string_from_format("%s/%s", path_instrucciones, nombre);
	t_list* lineas = cargar_instrucciones(ruta);

	t_cod_operacion respuesta = OP_ERROR;
	if (lineas != NULL) {
		char* clave = string_itoa(jid);
		pthread_mutex_lock(&mutex_jobs);
		dictionary_put(jobs_instrucciones, clave, lineas); // en el diccionario cargo las lineas identificandolas por el JID del job
		pthread_mutex_unlock(&mutex_jobs);
		free(clave);


        crear_tabla_paginas_job(jid, ruta, logger); //Creo la tabla, 
        respuesta = OP_OK;
		log_info(logger, "## JID: %u - Job Creado", jid);

	} else {
		log_error(logger, "## JID: %u - No se pudo abrir el archivo: %s", jid, ruta);
	}

	free(ruta);
	free(nombre);
	enviar_paquete(crear_paquete(crear_buffer(0), respuesta), socket_cliente_local);
}

/* Core -> Placa: jid + pc. Responde OP_OK + string de la instruccion */
static void atender_fetch(t_paquete* paquete, int socket_cliente_local, t_log* logger){ //bien
	uint32_t jid = leer_uint32_buffer(paquete->buffer);
	uint32_t pc  = leer_uint32_buffer(paquete->buffer);

	usleep(retardo_memoria_global * 1000);

	char* clave = string_itoa(jid);
	char* instruccion = NULL;
	pthread_mutex_lock(&mutex_jobs);
	t_list* lineas = dictionary_get(jobs_instrucciones, clave);
	if (lineas != NULL && pc < (uint32_t) list_size(lineas))    // si el pc sea menor a la cantidad de lineas
		instruccion = string_duplicate(list_get(lineas, pc)); //obtengo la instruccion
	pthread_mutex_unlock(&mutex_jobs); //libero el recurso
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

//Funciones de buffer que solo uso yo
/*---------------FUNCIONES-DE-BUFFER---------------*/

void agregar_int32_a_buffer(t_buffer* buffer, int32_t data) {
    agregar_a_buffer(buffer, &data, sizeof(int32_t));
}

void agregar_buffer_a_buffer(t_buffer* buffer, void* data, uint32_t size) {
    agregar_a_buffer(buffer, &size, sizeof(uint32_t));
    agregar_a_buffer(buffer, data,  size);
}

void* leer_buffer_a_buffer(t_buffer* buffer, uint32_t size) {
    void* data = malloc(size);
    leer_buffer(buffer, data, size);
    return data;
}

/*---------------FUNCIONES-DE-BUFFER---------------*/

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

		log_warning(logger, "El handshake recibido no encaja con ninguna operacion conocida! Solo deben conectarse Core y Planificador");
		//log_info(logger,"Asumo que ya lo atendi"); //despues borro esto!
		return NULL;
		//break;
	}

	while (1) {
		t_paquete* paquete = recibir_paquete(socket_cliente_local);
		if (paquete == NULL) break;

		switch (paquete->codigo_operacion) {
		case OP_CREAR_JOB:	//AGREGAR A UTILS.H se fue en el merge parece
			atender_crear_job(paquete, socket_cliente_local, logger);
			break;
		case OP_FETCH_INSTRUCCION:
			atender_fetch(paquete, socket_cliente_local, logger);
			break;

        case OP_ASIGNAR_ESPACIO: {
            uint32_t jid = leer_uint32_buffer(paquete->buffer);
            uint32_t tam = leer_uint32_buffer(paquete->buffer);
            int32_t dir_logica = asignar_espacio_job(jid, tam, logger);

            t_buffer* buffer = crear_buffer(sizeof(int32_t));
            agregar_int32_a_buffer(buffer, dir_logica);
            enviar_paquete(crear_paquete(buffer, (dir_logica >= 0) ? OP_OK : OP_ERROR), socket_cliente_local);
            break;
        }

        case OP_LIBERAR_ESPACIO: {
            uint32_t jid = leer_uint32_buffer(paquete->buffer);
            uint32_t dir_logica = leer_uint32_buffer(paquete->buffer);
            bool ok = liberar_espacio_job(jid, dir_logica, logger);
            enviar_paquete(crear_paquete(crear_buffer(0), ok ? OP_OK : OP_ERROR), socket_cliente_local);
            break;
        }

        case OP_OBTENER_MARCO: {
            uint32_t jid = leer_uint32_buffer(paquete->buffer);
            uint32_t nro_pag = leer_uint32_buffer(paquete->buffer);
            bool es_page_fault = false;
            int32_t marco = obtener_marco_pagina(jid, nro_pag, &es_page_fault, logger);

            if (es_page_fault) {
                enviar_paquete(crear_paquete(crear_buffer(0), OP_PAGE_FAULT), socket_cliente_local);
            } else {
                t_buffer* buffer = crear_buffer(sizeof(int32_t));
                agregar_int32_a_buffer(buffer, marco);
                enviar_paquete(crear_paquete(buffer, OP_OK), socket_cliente_local);
            }
            break;
        }

        case OP_CARGAR_PAGINA: {
            uint32_t jid = leer_uint32_buffer(paquete->buffer);
            uint32_t nro_pag = leer_uint32_buffer(paquete->buffer);
            bool ok = cargar_pagina_a_ram(jid, nro_pag, logger);
            enviar_paquete(crear_paquete(crear_buffer(0), ok ? OP_OK : OP_ERROR), socket_cliente_local);
            break;
        }

        case OP_LEER_MEMORIA: {
            uint32_t jid = leer_uint32_buffer(paquete->buffer);
            uint32_t dir_fisica = leer_uint32_buffer(paquete->buffer);
            uint32_t tam = leer_uint32_buffer(paquete->buffer);

            void* buffer_datos = malloc(tam);
            bool ok = leer_memoria_usuario(dir_fisica, tam, buffer_datos, logger);

            if (ok) {
                log_info(logger, "## JID: %u - Lectura - Dir. Física: %u - Tamaño: %u", jid, dir_fisica, tam);
                t_buffer* buffer = crear_buffer(sizeof(uint32_t) + tam);
                agregar_buffer_a_buffer(buffer, buffer_datos, tam);
                enviar_paquete(crear_paquete(buffer, OP_OK), socket_cliente_local);
            } else {
                enviar_paquete(crear_paquete(crear_buffer(0), OP_ERROR), socket_cliente_local);
            }
            free(buffer_datos);
            break;
        }

        case OP_ESCRIBIR_MEMORIA: {
            uint32_t jid = leer_uint32_buffer(paquete->buffer);
            uint32_t dir_fisica = leer_uint32_buffer(paquete->buffer);
            uint32_t tam = leer_uint32_buffer(paquete->buffer);
            void* datos = leer_buffer_a_buffer(paquete->buffer, tam);

            bool ok = escribir_memoria_usuario(dir_fisica, tam, datos, logger);
            if (ok) {
                log_info(logger, "## JID: %u - Escritura - Dir. Física: %u - Tamaño: %u", jid, dir_fisica, tam);
            }
            enviar_paquete(crear_paquete(crear_buffer(0), ok ? OP_OK : OP_ERROR), socket_cliente_local);
            free(datos);
            break;
        }

        case OP_DESLOCKEAR_PAGINAS: {
            uint32_t jid = leer_uint32_buffer(paquete->buffer);
            deslockear_paginas_job(jid, logger);
            enviar_paquete(crear_paquete(crear_buffer(0), OP_OK), socket_cliente_local);
            break;
        }

        case OP_FINALIZAR_JOB: {
            uint32_t jid = leer_uint32_buffer(paquete->buffer);
            finalizar_job_memoria(jid, logger);
            enviar_paquete(crear_paquete(crear_buffer(0), OP_OK), socket_cliente_local);
            break;
        }

        case OP_TAM_PAGINA:{    //nueva OP -> envio el tamaño de una pagina al core
            t_buffer* buffer = crear_buffer(sizeof(uint32_t));
            agregar_int32_a_buffer(buffer, tam_pagina_global);
            enviar_paquete(crear_paquete(buffer, OP_OK), socket_cliente_local);
            break;
        }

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

/*---------------CONSOLA-INTERACTIVA--------------------*/
void* hilo_consola_interactiva(void* arg) {
    //t_log* logger = (t_log*)arg;
    char* leido;

    while (1) {
        leido = readline("PLACA_SHELL> ");
        if (!leido) break;

        if (strcmp(leido, "INFO") == 0) {
            pthread_mutex_lock(&mutex_memoria);
            pthread_mutex_lock(&mutex_offload);

            uint32_t marcos_ocupados = 0;
            uint32_t marcos_lockeados = 0;

            for (uint32_t i = 0; i < cant_marcos; i++) {
                if (tabla_marcos[i].ocupado) {
                    marcos_ocupados++;
                    t_tabla_paginas* tabla = buscar_tabla_job(tabla_marcos[i].jid_duenio);
                    if (tabla) {
                        t_pagina_entry* page = list_get(tabla->paginas, tabla_marcos[i].nro_pagina_del_duenio);
                        if (page && page->lockeada) marcos_lockeados++;
                    }
                }
            }

            uint32_t bloques_offload_ocupados = cant_bloques_offload - contar_bloques_libres_offload();
            double pct_memoria = ((double)marcos_ocupados / cant_marcos) * 100.0;
            double pct_offload = ((double)bloques_offload_ocupados / cant_bloques_offload) * 100.0;

            printf("\n========== ESTADO DE PLACA (INFO) ==========\n");
            printf("Memoria RAM Ocupada: %.2f%% (%u/%u marcos)\n", pct_memoria, marcos_ocupados, cant_marcos);
            printf("Offload Ocupado:     %.2f%% (%u/%u bloques)\n", pct_offload, bloques_offload_ocupados, cant_bloques_offload);
            printf("Marcos Libres:       %u\n", cant_marcos - marcos_ocupados);
            printf("Marcos Lockeados:    %u\n", marcos_lockeados);
            printf("Jobs Activos:        %d\n", list_size(lista_tablas_de_paginas));
            printf("===========================================\n\n");

            pthread_mutex_unlock(&mutex_offload);
            pthread_mutex_unlock(&mutex_memoria);

        } else if (strcmp(leido, "TLS") == 0) {
            pthread_mutex_lock(&mutex_memoria);
            printf("\n========== LISTADO DE JOBS (TLS) ==========\n");
            for (int i = 0; i < list_size(lista_tablas_de_paginas); i++) {
                t_tabla_paginas* tabla = list_get(lista_tablas_de_paginas, i);
                uint32_t paginas_residentes = 0;
                for (int j = 0; j < list_size(tabla->paginas); j++) {
                    t_pagina_entry* p = list_get(tabla->paginas, j);
                    if (p->presente) paginas_residentes++;
                }
                printf("Job JID: %u | Pág. Residentes: %u | Pág. Totales: %d\n", 
                       tabla->jid, paginas_residentes, list_size(tabla->paginas));
            }
            printf("===========================================\n\n");
            pthread_mutex_unlock(&mutex_memoria);
        } else if (strlen(leido) > 0) {
            printf("Comando no reconocido. Comandos válidos: INFO, TLS\n");
        }

        free(leido);
    }
    return NULL;
}

/*---------------FIN-CONSOLA-INTERACTIVA--------------------*/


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

