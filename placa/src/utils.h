#include <utils/hello.h>
#include <readline/readline.h>

/*typedef struct {
    t_log* logger;
    int socket_cliente;
}t_args_thread;
*/
/*---------------------VARIABLES GLOBALES-------------*/
t_dictionary*   jobs_instrucciones;                       /* JID (string) -> t_list* de lineas */
pthread_mutex_t mutex_jobs = PTHREAD_MUTEX_INITIALIZER;   /* Planificador y Cores usan el diccionario a la vez */
char*           path_instrucciones;
int             retardo_memoria = 0;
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
/*------------------------PROXIMAS-FUNCIONES---------------------------------*/
/*--OBTENER_INSTRUCCIONES(INT ID_JOB, INT PC); */
/*--CREAR_OFFLOAD(CHAR* PATH, INT TAMANIO);*/

/*---------------------------REEMPLAZO-DE-PAGINA----------------------------*/
/*
1) DIRECCION HAY_MARCOS_LIBRES();
2) DIRECCION_PAG SELECCIONAR_VICTIMA();
**EL CONJUNTO RECIDENTE PUEDE SER UNA LISTA CON EL MISMO NOMBRE QUE ALAMCENE LAS PAG CARGADAS
3) BOOL ESTA_LOCKEADA( T_PAG* PAGINA); -> UTILIZARIA LA LISTA DE PAGINAS ALAMCENADAS
**CREAR ALGORITMOS LRU Y CLOCK MODIFICADO

OPERACIONES
-CREACION_JOB(INT JID, CHAR* NOMBRE_A_PSEUDO);
-ASIGNAR_ESPACIO(INT JID, INT TAMANIO); -> SI FALTA ESPACIO LE DIGO AL PLANI QUE FINALICE EL JOB
-LIBERAS_ESPACIO(INT JID, INT DIRECCION_LOG); -> LIBERA TODO LO QUE USE EL JOB
-OBTENER_MARCO(INT JID, INT NUM_PAG);

BOOL ESTA_EN_MP(PAG);-> SI ESTA LA PAG SE LOCKEA, SI NO DEVUELVE PAGE FAULT AL CORE
-LOCKEAR_PAG();
*/
/*---------------------------REEMPLAZO-DE-PAGINA----------------------------*/

/*------------------------PROXIMAS-FUNCIONES---------------------------------*/
