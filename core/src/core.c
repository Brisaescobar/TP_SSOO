#include <utils/hello.h>
#include <core.h>
#include <mmu/mmu.h>
#include <instrucciones/instrucciones.h>

// ------------------------- 
//  Variables globales
// ------------------------- 
uint32_t    core_id = 0;
t_log*      logger_core  = NULL;
t_config*   config  = NULL;
int         planificador = -1;
int         placa = -1;
int         respuestas_syscall_ok = 1;
uint32_t    respuestas_syscall_valor = 0;

t_contexto_job contexto_actual;
int desalojar = 0;
int core_activo = 1;

int hay_interrupcion = 0;
uint32_t jid_interrupcion = 0;
pthread_mutex_t mutex_interrupcion = PTHREAD_MUTEX_INITIALIZER;

sem_t sem_job;
sem_t sem_respuesta_syscall;

static void atender_respuesta_syscall (t_paquete* paquete, int ok) {
    respuestas_syscall_ok = ok;
    respuestas_syscall_valor = 0;
    if(ok && paquete->buffer->size >= sizeof(uint32_t)) {
        respuestas_syscall_valor = leer_uint32_buffer(paquete->buffer);
    }
    sem_post(&sem_respuesta_syscall);
}

// ------------------------- 
//  Hilo que escucha al planificador
// ------------------------- 

static void atender_despacho_job (t_paquete* paquete){
    contexto_actual.jid = leer_uint32_buffer(paquete->buffer);
    leer_buffer(paquete->buffer, &contexto_actual.registros, sizeof(t_registros_core));

    pthread_mutex_lock(&mutex_interrupcion);
    hay_interrupcion = 0;
    pthread_mutex_unlock(&mutex_interrupcion);

    sem_post(&sem_job);
}

static void atender_interrupcion (t_paquete* paquete){
    pthread_mutex_lock(&mutex_interrupcion);
    jid_interrupcion = leer_uint32_buffer(paquete->buffer);
    hay_interrupcion = 1;
    pthread_mutex_unlock(&mutex_interrupcion);
}

static void* hilo_escucha_planificador (void* arg) {
    while (1) {
        t_paquete* paquete = recibir_paquete(planificador);
        if (paquete == NULL) {
            log_warning(logger_core, "## PLanificador desconectado, finalizando COre");
            core_activo = 0;
            sem_post(&sem_job);
            sem_post(&sem_respuesta_syscall);
            return NULL;
        }

        switch (paquete->codigo_operacion) {
        case OP_DESPACHAR_JOB: atender_despacho_job(paquete);
            break;
        case OP_INTERRUPCION: atender_interrupcion(paquete);
            break;
        case OP_OK: atender_respuesta_syscall(paquete, 1);
            break;
        case OP_ERROR: atender_respuesta_syscall(paquete, 0);
            break;
        default:log_debug(logger_core, "Paquete inesperado: %d", paquete->codigo_operacion);
            break;
        }

        destruir_paquete(paquete);
    }
    return NULL;
}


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
    //  Configuracion y logger_core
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
    logger_core = log_create(nombre_log, "CORE", true, log_level_from_string(config_get_string_value(config, "LOG_LEVEL")));
    log_info(logger_core, "## Core %u iniciando ...", core_id);

    // ------------------------- 
    //  Conexiones
    // ------------------------- 
    planificador = crear_conexion(
        config_get_string_value(config, "IP_PLANIFICADOR"),
        config_get_string_value(config, "PUERTO_PLANIFICADOR"));

    handshake_cliente(planificador, CORE, logger_core);
    log_info(logger_core, "## Conectado a Planificador exitosamente");

    placa = crear_conexion(
        config_get_string_value(config, "IP_PLACA"),
        config_get_string_value(config, "PUERTO_PLACA"));

    handshake_cliente(placa, CORE, logger_core);
    log_info(logger_core, "## Conectado a Placa exitosamente");
    mmu_inicializar();


    t_buffer* buffer = crear_buffer(sizeof(uint32_t));
    agregar_uint32_a_buffer(buffer, core_id);
    enviar_paquete(crear_paquete(buffer, OP_OK),planificador);

    t_paquete* respuesta = recibir_paquete(planificador); 
    if (respuesta) {
        log_info(logger_core, "## Paquete enviado y recibido correctamente");
        destruir_paquete(respuesta);
    } else {
        log_error(logger_core, "## Error: No llego la respuesta Marta");
    }

    // ------------------------- 
    //  Esperar Jobs
    // ------------------------- 
    sem_init(&sem_job, 0, 0);
    sem_init(&sem_respuesta_syscall, 0, 0);

    pthread_t hilo;
    pthread_create(&hilo, NULL, hilo_escucha_planificador, NULL);
    pthread_detach(hilo);

    log_info(logger_core, "## Core %u esperando Jobs", core_id);
    while(1){
        sem_wait(&sem_job);            // lo libera el hilo de escucha al recibir un job
        if (!core_activo) break;       // el planificador se desconecto

        desalojar = 0;
        mmu_ceder_paginas();
        ciclo_instruccion();
    }

    // ------------------------- 
    //  Limpieza
    // ------------------------- 
    close(planificador);
    close(placa);
    config_destroy(config);
    log_destroy(logger_core);

    return EXIT_SUCCESS;
}