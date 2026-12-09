#include <utils/hello.h>
#include "planificador.h"


int fd_storage;
int fd_placa;
char* storage_ip = NULL;
char* storage_puerto = NULL;

sem_t sem_new;                       
sem_t sem_grado; 
sem_t sem_ready;                    

t_log* logger = NULL;
pthread_mutex_t mutex_lista_cores;
sem_t sem_cores_disponibles;

t_queue* cola_new;
t_list*  lista_ready;
t_list*  lista_exec;
t_list*  lista_blocked;
t_list*  lista_cores;

pthread_mutex_t mutex_placa = PTHREAD_MUTEX_INITIALIZER;  // fd_placa se comparte entre hilos
pthread_mutex_t mutex_storage = PTHREAD_MUTEX_INITIALIZER;  // fd_storage se comparte entre hilos
_Atomic uint32_t proximo_jid = 1;



pthread_mutex_t mutex_new     = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_ready   = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_exec    = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_blocked = PTHREAD_MUTEX_INITIALIZER;

t_algoritmo algoritmo_planificacion;
int quantum_rr;
int grado_multiprogramacion;
double estimacion_inicial = 10000;
double hrrn_alfa = 0.5;
char*  path_datos = "./";
int    retardo_loader = 0;
char*  path_reportes = "reportes.log";

static bool  crear_job_en_placa(t_job* job);
static void* hilo_quantum(void* arg);

int main(int argc, char* argv[]) {

if (argc != 3){
    printf("Error, cantidad de argumentos invalidos");
    abort();
}

char* puerto_escucha;
char* ip_placa;
char* puerto_placa;
char* ip_storage;
char* puerto_storage;
char* log_level_str;
char* algoritmo_str;

//Inicializar listas y sincronización
lista_cores = list_create();
pthread_mutex_init(&mutex_lista_cores, NULL);    
sem_init(&sem_cores_disponibles, 0, 0);

//Inicializar el mutex
pthread_mutex_init(&mutex_lista_cores, NULL);    


t_config* config = config_create(argv[1]);


if (config != NULL &&
    config_has_property(config, "PUERTO_ESCUCHA") &&
    config_has_property(config, "IP_PLACA") &&
    config_has_property(config, "PUERTO_PLACA") &&
    config_has_property(config, "IP_STORAGE") &&
    config_has_property(config, "PUERTO_STORAGE") &&
    config_has_property(config, "LOG_LEVEL") &&
    config_has_property(config, "ALGORITMO_PLANIFICACION") &&
    config_has_property(config, "RR_QUANTUM") &&
    config_has_property(config, "GRADO_MULTIPROGRAMACION"))
{
    puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");
    ip_placa       = config_get_string_value(config, "IP_PLACA");
    puerto_placa   = config_get_string_value(config, "PUERTO_PLACA");
    ip_storage     = config_get_string_value(config, "IP_STORAGE");
    puerto_storage = config_get_string_value(config, "PUERTO_STORAGE");
    log_level_str  = config_get_string_value(config, "LOG_LEVEL");
    algoritmo_str  = config_get_string_value(config, "ALGORITMO_PLANIFICACION");
    quantum_rr              = config_get_int_value(config, "RR_QUANTUM");
    grado_multiprogramacion = config_get_int_value(config, "GRADO_MULTIPROGRAMACION");
    
    // parametros para hrrn (si faltan, quedan los valores por defecto)
    if (config_has_property(config, "ESTIMACION_INICIAL"))
        estimacion_inicial = config_get_double_value(config, "ESTIMACION_INICIAL");
    if (config_has_property(config, "HRRN_ALFA"))
        hrrn_alfa = config_get_double_value(config, "HRRN_ALFA");
    if (config_has_property(config, "PATH_DATOS"))
        path_datos = config_get_string_value(config, "PATH_DATOS");
    if (config_has_property(config, "RETARDO_LOADER"))
        retardo_loader = config_get_int_value(config, "RETARDO_LOADER");
    if (config_has_property(config, "PATH_REPORTES"))
        path_reportes = config_get_string_value(config, "PATH_REPORTES");

    // Crear el logger y verificarlo
    t_log_level nivel = log_level_from_string(log_level_str);
    logger = log_create("planificador.log", "PLANIFICADOR", true, nivel);
    if (logger == NULL) {
        printf("Error al iniciar logger");
        config_destroy(config);
        exit(EXIT_FAILURE);
    }

    // Decidir el algoritmo
    if      (strcmp(algoritmo_str, "FIFO") == 0) algoritmo_planificacion = ALG_FIFO;
    else if (strcmp(algoritmo_str, "RR")   == 0) algoritmo_planificacion = ALG_RR;
    else if (strcmp(algoritmo_str, "HRRN") == 0) algoritmo_planificacion = ALG_HRRN;
    else {
        log_error(logger, "Algoritmo de planificacion invalido: %s", algoritmo_str);
        exit(EXIT_FAILURE);
    }

    log_info(logger, "Planificador iniciado correctamente");
} else {
    printf("Error: No se pudo cargar el archivo .config");
    if (config != NULL) config_destroy(config);
    exit(EXIT_FAILURE);
}

    
    // Conexion a la placa
    fd_placa = crear_conexion(ip_placa, puerto_placa);
    handshake_cliente(fd_placa, PLANIFICADOR, logger);
    log_info(logger, "Conectado a la Placa exitosamente");

    // Conexion al storage
    fd_storage = crear_conexion(ip_storage, puerto_storage);
    handshake_cliente(fd_storage, PLANIFICADOR, logger);
    log_info(logger, "Conectado al Storage exitosamente");
    storage_ip     = strdup(ip_storage);       // se guardan para poder reconectar
    storage_puerto = strdup(puerto_storage);

    signal(SIGPIPE, SIG_IGN);    // si un Core se cae, send no mata al Planificador

    inicializar_colas();         // UNA sola vez
    sem_init(&sem_new, 0, 0);
    sem_init(&sem_ready, 0, 0);
    sem_init(&sem_grado, 0, grado_multiprogramacion);
    sem_init(&sem_cores_disponibles, 0, 0);

    iniciar_servicios();         // Loader, Labeler y Logger (un hilo y una cola cada uno)
    pthread_t hilo_lp, hilo_cp;
    pthread_create(&hilo_lp, NULL, planificador_largo_plazo, NULL);
    pthread_detach(hilo_lp);
    pthread_create(&hilo_cp, NULL, planificador_corto_plazo, NULL);
    pthread_detach(hilo_cp);

    crear_job(0, argv[2]);

    int fd_servidor = iniciar_servidor(puerto_escucha, logger);
    pthread_t thread_servidor;
    pthread_create(&thread_servidor, NULL, hilo_servidor, &fd_servidor);
    pthread_join(thread_servidor, NULL);

    log_destroy(logger);
    config_destroy(config);
    return 0;
}

static uint64_t ahora_ms(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000ULL + tv.tv_usec / 1000ULL;
}

//---------------------CREACION DE JOB----------------------//

t_job* crear_job(uint32_t jid, const char* path_pseudocodigo) {
    t_job* job = calloc(1, sizeof(t_job));   // calloc deja todo en 0 jeje -> registros, contadores y acumuladores
    if (job == NULL) return NULL;

    uint64_t ahora = ahora_ms();

    job->contexto.jid = jid;                 // los registros ya quedan en 0 por el calloc
    job->path_pseudocodigo = strdup(path_pseudocodigo);
    job->estimacion = estimacion_inicial;
    job->estado = JOB_NEW;
    job->ts_creacion = ahora;
    job->ts_ultimo_cambio = ahora;           // desde aca empieza a contar el tiempo en job_NEW

    pthread_mutex_lock(&mutex_new);
    queue_push(cola_new, job);
    pthread_mutex_unlock(&mutex_new);

    log_info(logger, "## (%u) Se crea el Job - Estado: NEW", jid);
    sem_post(&sem_new);
    return job;
}

void finalizar_job(t_job* job, const char* motivo) {
    uint32_t jid = job->contexto.jid;

    cambiar_estado(job, JOB_EXIT);   // acumula tiempos del estado que deja y lo saca de su cola

    uint64_t ahora = ahora_ms();
    uint64_t t_total = (ahora >= job->ts_creacion) ? ahora - job->ts_creacion : 0;

    log_info(logger,
        "## (%u) finalizó su ejecución con motivo de %s. Estadísticas: "
        "Tiempo total: %lu ms - Espera en READY: %lu ms - Ingreso (NEW): %lu ms - "
        "Memoria dinámica máx: %u - Syscalls: %u - Page Faults: %u - READY->EXEC: %u",
        jid, motivo, t_total, job->t_acum_ready, job->t_acum_new,
        job->mem_dinamica_max, job->cant_syscalls,
        job->cant_page_faults, job->cant_ready_a_exec);

    // TODO: avisar a la Placa (op. finalizar Job con el JID), con el mutex del socket
    placa_finalizar_job(jid); 

    sem_post(&sem_grado);            // libera el cupo de multiprogramación

    if (job->asignaciones != NULL)
        list_destroy_and_destroy_elements(job->asignaciones, free);
    free(job->path_pseudocodigo);
    free(job);
}

//--------------------COLAS PARA ESTADOS--------------------//
void inicializar_colas(void) {
    cola_new      = queue_create();
    lista_ready   = list_create();
    lista_exec    = list_create();
    lista_blocked = list_create();
    lista_cores   = list_create();
}

void destruir_colas(void) {
    queue_destroy(cola_new);
    list_destroy(lista_ready);
    list_destroy(lista_exec);
    list_destroy(lista_blocked);
    list_destroy(lista_cores);
}


const char* estado_a_string(t_estado_job e) {
    switch (e) {
        case JOB_NEW:     return "NEW";
        case JOB_READY:   return "READY";
        case JOB_EXEC:    return "EXEC";
        case JOB_BLOCKED: return "BLOCKED";
        case JOB_EXIT:    return "EXIT";
    }
    return "?";
}

// Saca al Job de la estructura del estado en que está. EXIT no tiene cola.
static void sacar_de_cola(t_job* job) {
    switch (job->estado) {
        case JOB_NEW:
            pthread_mutex_lock(&mutex_new);
            list_remove_element(cola_new->elements, job);
            pthread_mutex_unlock(&mutex_new);
            break;
        case JOB_READY:
            pthread_mutex_lock(&mutex_ready);
            list_remove_element(lista_ready, job);
            pthread_mutex_unlock(&mutex_ready);
            break;
        case JOB_EXEC:
            pthread_mutex_lock(&mutex_exec);
            list_remove_element(lista_exec, job);
            pthread_mutex_unlock(&mutex_exec);
            break;
        case JOB_BLOCKED:
            pthread_mutex_lock(&mutex_blocked);
            list_remove_element(lista_blocked, job);
            pthread_mutex_unlock(&mutex_blocked);
            break;
        case JOB_EXIT:
            break;
    }
}

static void agregar_a_cola(t_job* job, t_estado_job nuevo) {
    switch (nuevo) {
        case JOB_NEW:
            pthread_mutex_lock(&mutex_new);
            queue_push(cola_new, job);
            pthread_mutex_unlock(&mutex_new);
            break;
        case JOB_READY:
            pthread_mutex_lock(&mutex_ready);
            list_add(lista_ready, job);
            pthread_mutex_unlock(&mutex_ready);
            break;
        case JOB_EXEC:
            pthread_mutex_lock(&mutex_exec);
            list_add(lista_exec, job);
            pthread_mutex_unlock(&mutex_exec);
            break;
        case JOB_BLOCKED:
            pthread_mutex_lock(&mutex_blocked);
            list_add(lista_blocked, job);
            pthread_mutex_unlock(&mutex_blocked);
            break;
        case JOB_EXIT:
            break; // no hay cola: lo cierra finalizar_job()
    }
}

void cambiar_estado(t_job* job, t_estado_job nuevo) {
    t_estado_job anterior = job->estado;
    uint64_t ahora = ahora_ms();
    uint64_t delta = (ahora >= job->ts_ultimo_cambio) ? ahora - job->ts_ultimo_cambio : 0;


    // Acumular el tiempo que estuvo en el estado que deja
    if (anterior == JOB_NEW)   job->t_acum_new   += delta;
    if (anterior == JOB_READY) job->t_acum_ready += delta;
    if (anterior == JOB_READY && nuevo == JOB_EXEC) job->cant_ready_a_exec++;

     // HRRN: al terminar una rafaga se estima la proxima
    if (nuevo == JOB_EXEC) job->ts_inicio_exec = ahora;
    if (anterior == JOB_EXEC) {
        double real = (ahora >= job->ts_inicio_exec) ? (double)(ahora - job->ts_inicio_exec) : 0;
        job->estimacion = hrrn_alfa * real + (1.0 - hrrn_alfa) * job->estimacion;
    }

    sacar_de_cola(job);          // mutex nunca anidados
    job->estado = nuevo;
    job->ts_ultimo_cambio = ahora;
    agregar_a_cola(job, nuevo);

    log_info(logger, "## (%u) Pasa del estado %s al estado %s",
             job->contexto.jid, estado_a_string(anterior), estado_a_string(nuevo));
}

// Pasa el Job de BLOCKED a READY. Si la operación trabajó sobre memoria del Job
// (frags != NULL), antes se deslockean sus páginas en la Placa.
void desbloquear_job(t_job* job, t_list* frags) {
    if (frags != NULL) placa_deslockear(job->contexto.jid);
    cambiar_estado(job, JOB_READY);
    sem_post(&sem_ready);
}

//---------------------------HILOS---------------------------
void* planificador_largo_plazo(void* arg) {
    while (1) {
        sem_wait(&sem_new);
        sem_wait(&sem_grado);

        pthread_mutex_lock(&mutex_new);
        t_job* job = queue_peek(cola_new);
        pthread_mutex_unlock(&mutex_new);

        if (!crear_job_en_placa(job)) {            // la Placa no pudo cargar el archivo
            finalizar_job(job, "ERROR_CREACION_PLACA");   // saca de NEW y devuelve el cupo
            continue;
        }
        cambiar_estado(job, JOB_READY);
        sem_post(&sem_ready);
    }
    return NULL;
}

// Response Ratio = (tiempo de espera en READY + estimacion) / estimacion.
// Se llama con mutex_ready tomado. Ante empate gana el que está primero en la lista (FIFO).
static t_job* seleccionar_hrrn(void) {
    t_job* mejor = NULL;
    double mejor_prioridad = -1;
    uint64_t ahora = ahora_ms();

    for (int i = 0; i < list_size(lista_ready); i++) {
        t_job* j = list_get(lista_ready, i);

        // ts_ultimo_cambio es el momento en que el Job entró a READY
        double espera = (ahora >= j->ts_ultimo_cambio) ? (double)(ahora - j->ts_ultimo_cambio) : 0;
        double s = j->estimacion > 0 ? j->estimacion : 1;     // evita dividir por 0
        double prioridad = (espera + s) / s;

        log_info(logger, "## (%u) - Prioridad HRRN calculada: %.4f - Estimación próxima ráfaga: %.2f",
                 j->contexto.jid, prioridad, j->estimacion);

        if (prioridad > mejor_prioridad) {
            mejor_prioridad = prioridad;
            mejor = j;
        }
    }
    return mejor;
}

static t_job* seleccionar_job_ready(void) {
    t_job* elegido = NULL;

    pthread_mutex_lock(&mutex_ready);
    switch (algoritmo_planificacion) {
        case ALG_FIFO:
        case ALG_RR:
            elegido = list_get(lista_ready, 0);
            break;
        case ALG_HRRN:
            // TODO:-> recorrer la lista, calcular prioridad y elegir la mayor
            elegido = seleccionar_hrrn();
            break;
    }
    pthread_mutex_unlock(&mutex_ready);

    return elegido;
}

// Busca un Core libre y lo marca ocupado. Devuelve NULL si no hay...
static t_core* reservar_core_libre(void) {
    t_core* core = NULL;

    pthread_mutex_lock(&mutex_lista_cores);
    for (int i = 0; i < list_size(lista_cores); i++) {
        t_core* c = list_get(lista_cores, i);
        if (c->libre) {
            c->libre = false;
            core = c;
            break;
        }
    }
    pthread_mutex_unlock(&mutex_lista_cores);

    return core;
}

void liberar_core(t_core* core) {
    pthread_mutex_lock(&mutex_lista_cores);
    core->libre = true;
    core->job_actual = NULL;
    pthread_mutex_unlock(&mutex_lista_cores);
    sem_post(&sem_cores_disponibles);
}

static void enviar_a_core(t_core* core, t_paquete* p) {
    pthread_mutex_lock(&core->mutex_envio);
    enviar_paquete(p, core->fd);          // enviar_paquete destruye el paquete
    pthread_mutex_unlock(&core->mutex_envio);
}

static void enviar_job_a_core(t_core* core, t_job* job) {
    t_buffer* b = crear_buffer(sizeof(uint32_t) + sizeof(t_registros_core));
    agregar_uint32_a_buffer(b, job->contexto.jid);
    agregar_a_buffer(b, &job->contexto.registros, sizeof(t_registros_core));
    enviar_a_core(core, crear_paquete(b, OP_DESPACHAR_JOB));
}

void* planificador_corto_plazo(void* arg) {
    while (1) {
        sem_wait(&sem_ready);
        sem_wait(&sem_cores_disponibles);

        t_core* core = reservar_core_libre();
        if (core == NULL) { sem_post(&sem_ready); continue; }

        t_job* job = seleccionar_job_ready();
        if (job == NULL) { liberar_core(core); continue; }   // READY vacía -> entonces devolvemos el core ;)

        pthread_mutex_lock(&mutex_lista_cores);
        core->job_actual = job;
        uint64_t seq = ++core->despachos;
        pthread_mutex_unlock(&mutex_lista_cores);

        cambiar_estado(job, JOB_EXEC);
        enviar_job_a_core(core, job);

        if (algoritmo_planificacion == ALG_RR) {
            t_args_quantum* a = malloc(sizeof(t_args_quantum));
            a->core = core; a->jid = job->contexto.jid; a->seq = seq;
            pthread_t h;
            pthread_create(&h, NULL, hilo_quantum, a);
            pthread_detach(h);
        }
    }
    return NULL;
}
static bool crear_job_en_placa(t_job* job) {
    t_buffer* b = crear_buffer(sizeof(uint32_t) + sizeof(uint32_t) + strlen(job->path_pseudocodigo) + 1);
    agregar_uint32_a_buffer(b, job->contexto.jid);
    agregar_string_a_buffer(b, job->path_pseudocodigo);

    pthread_mutex_lock(&mutex_placa);
    enviar_paquete(crear_paquete(b, OP_CREAR_JOB), fd_placa);
    t_paquete* r = recibir_paquete(fd_placa);
    pthread_mutex_unlock(&mutex_placa);

    bool ok = (r != NULL && r->codigo_operacion == OP_OK);
    if (r) destruir_paquete(r);
    return ok;
}

static void* hilo_quantum(void* arg) {
    t_args_quantum* a = arg;
    usleep(quantum_rr * 1000);

    bool interrumpir = false;
    pthread_mutex_lock(&mutex_lista_cores);
    // liberar_core() pone job_actual en NULL ANTES de que se libere el Job
    if (a->core->job_actual != NULL &&
        a->core->job_actual->contexto.jid == a->jid &&
        a->core->despachos == a->seq)
        interrumpir = true;
    pthread_mutex_unlock(&mutex_lista_cores);

    if (interrumpir) {
        t_buffer* b = crear_buffer(sizeof(uint32_t));
        agregar_uint32_a_buffer(b, a->jid);
        enviar_a_core(a->core, crear_paquete(b, OP_INTERRUPCION));
    }
    free(a);
    return NULL;
}

static void manejar_desconexion_core(t_core* core) {
    pthread_mutex_lock(&mutex_lista_cores);
    list_remove_element(lista_cores, core);
    t_job* job = core->job_actual;
    bool estaba_libre = core->libre;
    core->job_actual = NULL;
    pthread_mutex_unlock(&mutex_lista_cores);

    if (job != NULL) {
        // El Job vuelve a READY y se deslockean sus páginas (enunciado)
        placa_deslockear(job->contexto.jid);
        cambiar_estado(job, JOB_READY);
        sem_post(&sem_ready);
    } else if (estaba_libre) {
        // Este Core había aportado un cupo a sem_cores_disponibles: lo retiramos
        sem_trywait(&sem_cores_disponibles);
    }
    close(core->fd);
    // no se hace free(core): el timer de RR todavía podría tener el puntero
}

void registrar_core(int fd) {
    t_paquete* p = recibir_paquete(fd);
    if (p == NULL) { close(fd); return; }
    uint32_t id = leer_uint32_buffer(p->buffer);
    destruir_paquete(p);

    enviar_paquete(crear_paquete(crear_buffer(0), OP_OK), fd);   // destraba al Core

    t_core* core = calloc(1, sizeof(t_core));
    core->id = id;
    core->fd = fd;
    core->libre = true;
    pthread_mutex_init(&core->mutex_envio, NULL);

    pthread_mutex_lock(&mutex_lista_cores);
    list_add(lista_cores, core);
    pthread_mutex_unlock(&mutex_lista_cores);

    log_info(logger, "## Módulo: CORE %u", id);
    sem_post(&sem_cores_disponibles);

    pthread_t h;
    pthread_create(&h, NULL, atender_core, core);
    pthread_detach(h);
}

void* atender_core(void* arg) {
    t_core* core = arg;

    while (1) {
        t_paquete* p = recibir_paquete(core->fd);
        if (p == NULL) { manejar_desconexion_core(core); return NULL; }

        pthread_mutex_lock(&mutex_lista_cores);
        t_job* job = core->job_actual;
        pthread_mutex_unlock(&mutex_lista_cores);
        
        if (job == NULL) {      // paquete tardío de un Core que ya no tiene Job: se ignora
            log_warning(logger, "Core %u envió op %d sin Job asignado", core->id, p->codigo_operacion);
            destruir_paquete(p);
            continue;
        }

        if (p->codigo_operacion == OP_DEVOLVER_JOB) {
            uint32_t jid    = leer_uint32_buffer(p->buffer);
            uint8_t  motivo = leer_uint8_buffer(p->buffer);
            t_registros_core regs;
            leer_buffer(p->buffer, &regs, sizeof(regs));
            job->contexto.registros = regs;     // guardar contexto antes de liberar el Core

            switch (motivo) {
            case FINALIZO: {                    // syscall EXIT
                char* instr = leer_string_buffer(p->buffer);
                free(instr);
                job->cant_syscalls++;
                log_info(logger, "## (%u) - Solicitó syscall: EXIT", jid);
                liberar_core(core);
                finalizar_job(job, "SUCCESS");
                break;
            }
              case BLOQUEADO: {                   // syscall bloqueante: instrucción, tamaño y fragmentos físicos
                char*    instr    = leer_string_buffer(p->buffer);
                uint32_t tamanio  = leer_uint32_buffer(p->buffer);
                uint32_t cantidad = leer_uint32_buffer(p->buffer);
                t_list*  frags    = NULL;       // NULL = la syscall no toca memoria (ej: DELETE_CHECKPOINT)
                if (cantidad > 0) {
                    frags = list_create();
                    for (uint32_t i = 0; i < cantidad; i++) {
                        t_frag* f = malloc(sizeof(t_frag));
                        f->dir_fisica = leer_uint32_buffer(p->buffer);
                        f->tamanio    = leer_uint32_buffer(p->buffer);
                        list_add(frags, f);
                    }
                }
                atender_syscall_bloqueante(core, job, instr, tamanio, frags);
                free(instr);
                break;
            }
            case PAGE_FAULT: {
                uint32_t pagina = leer_uint32_buffer(p->buffer);
                atender_page_fault(core, job, pagina);
                break;
            }
            case INTERRUPCION:
            case FIN_QUANTUM:
                log_info(logger, "## (%u) - Desalojado por fin de quantum", jid);
                liberar_core(core);
                cambiar_estado(job, JOB_READY);
                sem_post(&sem_ready);
                break;
            case ERROR_SYSCALL:                 // el Core no pudo seguir (ej: ALLOC rechazado)
                liberar_core(core);
                finalizar_job(job, job->motivo_fin ? job->motivo_fin : "ERROR_SYSCALL");
                break;
            default:
                log_warning(logger, "(%u) motivo de devolución desconocido: %u", jid, motivo);
                break;
            }

    } else if (p->codigo_operacion == OP_SYSCALL) {
            leer_uint32_buffer(p->buffer);                  // jid (ya conocemos el Job por el Core)
            char* linea = leer_string_buffer(p->buffer);    // "INIT_JOB x" / "ALLOC n" / "FREE dir"
            atender_syscall_no_bloqueante(core, job, linea);
            free(linea);
        }
        destruir_paquete(p);
    }
}