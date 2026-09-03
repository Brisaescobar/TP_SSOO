#include<utils/hello.h>
#include <readline/readline.h>

char* ruta_config= "/home/utnso/tp-2026-2c-kernel-con-limon/placa/src/configuracion.config"; 
/*------------------FUNCIONES-DE-INICIO------------------*/
t_config * iniciar_config(char* ruta);
t_log * iniciar_log(t_config* config);
void leer_consola(t_log * logger);
void terminar_placa(t_config * config, t_log * logger);
/*------------------FIN-DE-FUNCIONES-DE-INICIO------------------*/
