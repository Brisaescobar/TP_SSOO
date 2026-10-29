#ifndef PLACA_H_
#define PLACA_H_
#include <utils/hello.h>
#include <readline/readline.h>
#include <math.h>
#include <time.h>

// --- ESTRUCTURAS DE MEMORIA VIRTUAL ---
typedef struct {
    uint32_t nro_pagina;
    uint32_t nro_marco;
    bool presente;             // true si está cargada en RAM física
    bool lockeada;             // true si está en uso por una instrucción/servicio
    bool uso;                  // Bit de uso (para CLOCK-M o LRU)
    bool modificado;           // Bit de modificación M (para CLOCK-M)
    uint32_t posicion_offload; // Offset dentro del archivo de Offload
    uint64_t ultimo_acceso; // ultimo acceso, para los algoritmos!
} t_pagina_entry;

typedef struct {
    uint32_t jid;
    t_list* paginas;           // Lista de (t_pagina_entry*)
    char* path_pseudocodigo;
} t_tabla_paginas;


typedef struct {
    uint32_t nro_marco;
    bool ocupado;
    uint32_t jid_duenio;
    uint32_t nro_pagina_del_duenio;
} t_marco;

/*---------------------VARIABLES GLOBALES-------------*/
extern t_dictionary*   jobs_instrucciones;                       /* JID (string) -> t_list* de lineas */
extern pthread_mutex_t mutex_jobs;   /* Planificador y Cores usan el diccionario a la vez */
extern char*           path_instrucciones;
//extern int             retardo_memoria;

// --- VARIABLES GLOBALES DE MEMORIA ---
extern void* memoria_usuario;       // Bloque contiguo de RAM
extern t_marco* tabla_marcos;       // Array de marcos de RAM
extern uint32_t cant_marcos;
extern t_list* lista_tablas_de_paginas;  // Lista de t_tabla_paginas*

extern FILE* archivo_offload; 
extern bool* tabla_bloques_offload;
extern uint32_t cant_bloques_offload;      // File descriptor del Offload
extern pthread_mutex_t mutex_offload; // Unificación de acceso a Offload en 1 solo hilo
extern pthread_mutex_t mutex_memoria; // Mutex global de RAM y estructuras
/*static char* algoritmo_reemplazo_global;

static uint64_t contador_accesos_lru;
static uint32_t puntero_clock;*/
// --- VARIABLES GLOBALES DE MEMORIA ---

/*---------------------VARIABLES GLOBALES-------------*/

/*---------------------FUNCIONES-DE-INICIO----------------------*/
t_config* iniciar_config(char* ruta);
t_log*    iniciar_log(t_config* config);
void      leer_consola(t_log* logger);
void      terminar_placa(t_config* config, t_log* logger);
void*     atender_cliente(void* args);
/*------------------FIN-DE-FUNCIONES-DE-INICIO------------------*/

/*----------------------FUNCIONES-DE-ENVIO-DE-MENSAJES---------------------*/
char* recibir_mensaje(int socket_cliente_local);
void  enviar_mensaje(int socket_cliente_local, char* mensaje);
/*------------------FIN-DE-FUNCIONES-DE-ENVIO-DE-MENSAJES------------------*/

/*------------------------------FUNCIONES-DE-MEMORIA------------------------------*/
void iniciar_memoria(t_config* config, t_log* logger);
//void finalizar_memoria(t_config* config);

//static int32_t reservar_bloque_offload(void);

int32_t asignar_espacio_job(uint32_t jid, uint32_t tam_bytes, t_log* logger);
bool liberar_espacio_job(uint32_t jid, uint32_t dir_logica, t_log* logger);

int32_t obtener_marco_pagina(uint32_t jid, uint32_t nro_pagina, bool* es_page_fault, t_log* logger);
bool cargar_pagina_a_ram(uint32_t jid, uint32_t nro_pagina, t_log* logger);

void deslockear_paginas_job(uint32_t jid, t_log* logger);
void finalizar_job_memoria(uint32_t jid, t_log* logger);

bool leer_memoria_usuario(uint32_t dir_fisica, uint32_t tam, void* destino, t_log* logger);
bool escribir_memoria_usuario(uint32_t dir_fisica, uint32_t tam, void* origen, t_log* logger);

void crear_tabla_paginas_job(uint32_t jid, char* ruta_pseudocodigo, t_log* logger);
t_tabla_paginas* buscar_tabla_job(uint32_t jid);
//static t_pagina_entry* seleccionar_victima_lru(uint32_t* marco_victima, uint32_t* jid_victima);

void* hilo_consola_interactiva(void* arg);
/*--------------------------FIN-DE-FUNCIONES-DE-MEMORIA---------------------------*/

/*----------------------FUNCIONES-BUFFER----------------------*/
void agregar_int32_a_buffer(t_buffer* buffer, int32_t data);
void agregar_buffer_a_buffer(t_buffer* buffer, void* data, uint32_t size);
void* leer_buffer_a_buffer(t_buffer* buffer, uint32_t size);
/*----------------------FUNCIONES-BUFFER----------------------*/

#endif /* PLACA_H_ */