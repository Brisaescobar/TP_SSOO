#include<utils/hello.h>
#include <readline/readline.h>
/*------------------*/

typedef struct{
    t_log* logger;
    int socket_cliente;
}t_args_thread;
typedef enum {
    PLACA=1,
    CORE,
    STORAGE,
    PLANIFICADOR
} t_handshake;


/*------------------FUNCIONES-DE-INICIO------------------*/
t_config * iniciar_config(char* ruta);
t_log * iniciar_log(t_config* config);
void leer_consola(t_log * logger);
void terminar_placa(t_config * config, t_log * logger);
void* atender_cliente(void* args);
/*------------------FIN-DE-FUNCIONES-DE-INICIO------------------*/
