#include <utils/hello.h>
#include <readline/readline.h>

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