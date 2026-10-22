#include "planificador.h"

// Cada Servicio atiende UN pedido por vez, en orden FIFO, con su propia cola y su propio hilo.

typedef struct {
    t_job*   job;
    char*    nombre;      // Loader: nombre del archivo
    uint32_t tamanio;
    t_list*  frags;       // t_frag* (el pedido es dueño de la lista)
} t_pedido;

typedef struct {
    const char*     nombre;
    t_queue*        cola;
    pthread_mutex_t mutex;
    sem_t           sem;
    bool          (*atender)(t_pedido* p, const char** motivo_error);
} t_servicio;

static bool atender_loader(t_pedido* p, const char** motivo_error);
static bool atender_labeler(t_pedido* p, const char** motivo_error);
static bool atender_logger(t_pedido* p, const char** motivo_error);

static t_servicio servicios[3] = {
    [SERV_LOADER]  = { .nombre = "Loader",  .atender = atender_loader  },
    [SERV_LABELER] = { .nombre = "Labeler", .atender = atender_labeler },
    [SERV_LOGGER]  = { .nombre = "Logger",  .atender = atender_logger  },
};

static pthread_mutex_t mutex_reportes = PTHREAD_MUTEX_INITIALIZER;

static void liberar_pedido(t_pedido* p) {
    if (p->frags) list_destroy_and_destroy_elements(p->frags, free);
    free(p->nombre);
    free(p);
}

static void* hilo_servicio(void* arg) {
    t_servicio* s = arg;

    while (1) {
        sem_wait(&s->sem);
        pthread_mutex_lock(&s->mutex);
        t_pedido* p = queue_pop(s->cola);
        pthread_mutex_unlock(&s->mutex);

        t_job* job = p->job;
        uint32_t jid = job->contexto.jid;

        log_info(logger, "## (%u) inicia %s", jid, s->nombre);

        const char* motivo_error = NULL;
        if (s->atender(p, &motivo_error)) {
            log_info(logger, "## (%u) finalizó %s y pasa a READY", jid, s->nombre);
            desbloquear_job(job, p->frags);          // deslockea las páginas y pasa a READY
        } else {
            placa_deslockear(jid);
            finalizar_job(job, motivo_error ? motivo_error : "ERROR_SERVICIO");
        }
        liberar_pedido(p);
    }
    return NULL;
}

void iniciar_servicios(void) {
    for (int i = 0; i < 3; i++) {
        servicios[i].cola = queue_create();
        pthread_mutex_init(&servicios[i].mutex, NULL);
        sem_init(&servicios[i].sem, 0, 0);

        pthread_t h;
        pthread_create(&h, NULL, hilo_servicio, &servicios[i]);
        pthread_detach(h);
    }
}

void encolar_servicio(t_tipo_servicio tipo, t_job* job, const char* nombre,
                      uint32_t tamanio, t_list* frags) {
    t_pedido* p = calloc(1, sizeof(t_pedido));
    p->job     = job;
    p->nombre  = nombre ? strdup(nombre) : NULL;
    p->tamanio = tamanio;
    p->frags   = frags;

    t_servicio* s = &servicios[tipo];
    pthread_mutex_lock(&s->mutex);
    queue_push(s->cola, p);
    pthread_mutex_unlock(&s->mutex);
    sem_post(&s->sem);                 // despierta al hilo del servicio
}

// ------------------------------ LOADER ------------------------------
// Lee 'tamanio' bytes del archivo (PATH_DATOS/nombre) y los escribe en la memoria del Job.
static bool atender_loader(t_pedido* p, const char** motivo_error) {
    usleep(retardo_loader * 1000);

    char* ruta = string_from_format("%s/%s", path_datos, p->nombre);
    FILE* f = fopen(ruta, "rb");
    if (f == NULL) {
        log_error(logger, "## (%u) - Loader: no se pudo abrir %s", p->job->contexto.jid, ruta);
        free(ruta);
        *motivo_error = "ERROR_LOADER";
        return false;
    }
    free(ruta);

    char* datos = calloc(1, p->tamanio ? p->tamanio : 1);   // si el archivo es más corto, se completa con ceros
    fread(datos, 1, p->tamanio, f);
    fclose(f);

    bool ok = escribir_fragmentos(p->job->contexto.jid, p->frags, datos, p->tamanio);
    free(datos);
    if (!ok) *motivo_error = "ERROR_LOADER";
    return ok;
}

// ------------------------------ LABELER ------------------------------
// Pide al usuario 'tamanio' caracteres por teclado y los escribe en la memoria del Job.
static bool atender_labeler(t_pedido* p, const char** motivo_error) {
    uint32_t jid = p->job->contexto.jid;
    char* datos = calloc(1, p->tamanio ? p->tamanio : 1);
    uint32_t cargados = 0;

    log_info(logger, "## (%u) - Ingrese %u caracteres:", jid, p->tamanio);

    while (cargados < p->tamanio) {
        char* linea = readline("");
        if (linea == NULL) break;                    // EOF en stdin: el resto queda en ceros

        uint32_t n = strlen(linea);
        if (n > p->tamanio - cargados) n = p->tamanio - cargados;
        memcpy(datos + cargados, linea, n);
        cargados += n;
        free(linea);

        if (cargados < p->tamanio)
            log_info(logger, "## (%u) - Faltan %u caracteres:", jid, p->tamanio - cargados);
    }

    bool ok = escribir_fragmentos(jid, p->frags, datos, p->tamanio);
    free(datos);
    if (!ok) *motivo_error = "ERROR_LABELER";
    return ok;
}

// ------------------------------ LOGGER ------------------------------
// Lee 'tamanio' bytes de la memoria del Job y los escribe en ASCII hexadecimal en PATH_REPORTES.
static bool atender_logger(t_pedido* p, const char** motivo_error) {
    uint32_t jid = p->job->contexto.jid;
    unsigned char* datos = malloc(p->tamanio ? p->tamanio : 1);

    if (!leer_fragmentos(jid, p->frags, datos)) {
        free(datos);
        *motivo_error = "ERROR_LOGGER";
        return false;
    }

    char* hex = malloc(p->tamanio * 2 + 1);
    for (uint32_t i = 0; i < p->tamanio; i++) sprintf(hex + i * 2, "%02X", datos[i]);
    hex[p->tamanio * 2] = '\0';

    pthread_mutex_lock(&mutex_reportes);
    FILE* f = fopen(path_reportes, "a");
    if (f != NULL) {
        fprintf(f, "## (%u) - %s\n", jid, hex);     // archivo distinto al log del módulo
        fclose(f);
    }
    pthread_mutex_unlock(&mutex_reportes);

    bool ok = (f != NULL);
    if (!ok) {
        log_error(logger, "## (%u) - Logger: no se pudo abrir %s", jid, path_reportes);
        *motivo_error = "ERROR_LOGGER";
    }
    free(hex);
    free(datos);
    return ok;
}