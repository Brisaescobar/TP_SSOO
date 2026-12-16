#include "planificador.h"

// ------------------------ SYSCALLS NO BLOQUEANTES ------------------------
// Llegan por OP_SYSCALL con el Job todavia ejecutando en el Core.
// Siempre se responde al Core (OP_OK [+ dato] / OP_ERROR) para que continue.

static void responder_core(t_core* core, t_cod_operacion op, t_buffer* b) {
    pthread_mutex_lock(&core->mutex_envio);
    enviar_paquete(crear_paquete(b ? b : crear_buffer(0), op), core->fd);
    pthread_mutex_unlock(&core->mutex_envio);
}

static void registrar_asignacion(t_job* job, uint32_t dir, uint32_t tam) {
    if (job->asignaciones == NULL) job->asignaciones = list_create();

    t_asignacion* a = malloc(sizeof(t_asignacion));
    a->dir_logica = dir;
    a->tamanio    = tam;
    list_add(job->asignaciones, a);

    job->mem_dinamica_actual += tam;
    if (job->mem_dinamica_actual > job->mem_dinamica_max)
        job->mem_dinamica_max = job->mem_dinamica_actual;
}

static void quitar_asignacion(t_job* job, uint32_t dir) {
    if (job->asignaciones == NULL) return;
    for (int i = 0; i < list_size(job->asignaciones); i++) {
        t_asignacion* a = list_get(job->asignaciones, i);
        if (a->dir_logica == dir) {
            job->mem_dinamica_actual -= a->tamanio;
            list_remove(job->asignaciones, i);
            free(a);
            return;
        }
    }
}

void atender_syscall_no_bloqueante(t_core* core, t_job* job, const char* linea) {
    char** partes = string_split((char*)linea, " ");
    uint32_t jid = job->contexto.jid;
    job->cant_syscalls++;
    log_info(logger, "## (%u) - Solicitó syscall: %s", jid, partes[0]);

    if (strcmp(partes[0], "INIT_JOB") == 0 && partes[1] != NULL) {
        crear_job(atomic_fetch_add(&proximo_jid, 1), partes[1]);
        responder_core(core, OP_OK, NULL);

    } else if (strcmp(partes[0], "ALLOC") == 0 && partes[1] != NULL) {
        uint32_t tam = (uint32_t)strtoul(partes[1], NULL, 10);
        uint32_t dir;
        if (placa_asignar(jid, tam, &dir)) {
            registrar_asignacion(job, dir, tam);
            t_buffer* b = crear_buffer(sizeof(uint32_t));
            agregar_uint32_a_buffer(b, dir);
            responder_core(core, OP_OK, b);             // dirección logica asignada
        } else {
            // Sin espacio en el Offload: el Job tiene que finalizar
            job->motivo_fin = "OUT_OF_MEMORY";
            responder_core(core, OP_ERROR, NULL);
        }

    } else if (strcmp(partes[0], "FREE") == 0 && partes[1] != NULL) {
        uint32_t dir = (uint32_t)strtoul(partes[1], NULL, 10);
        if (placa_liberar(jid, dir)) {
            quitar_asignacion(job, dir);
            responder_core(core, OP_OK, NULL);
        } else {
            responder_core(core, OP_ERROR, NULL);
        }

    } else {
        log_warning(logger, "(%u) syscall no bloqueante desconocida: %s", jid, linea);
        responder_core(core, OP_ERROR, NULL);
    }
    string_array_destroy(partes);
}

// ------------------------- SYSCALLS BLOQUEANTES -------------------------
// Llegan por OP_DEVOLVER_JOB (motivo BLOQUEADO): el Core ya devolvio el contexto.

typedef struct {
    t_job*   job;
    char*    syscall;     // SAVE_CHECKPOINT / LOAD_CHECKPOINT / DELETE_CHECKPOINT
    char*    nombre;
    uint32_t tamanio;
    t_list*  frags;       // NULL en DELETE_CHECKPOINT
} t_args_checkpoint;

static void* hilo_checkpoint(void* arg) {
    t_args_checkpoint* a = arg;
    uint32_t jid = a->job->contexto.jid;
    const char* error = NULL;          // si queda NULL, el Job vuelve a READY

    if (strcmp(a->syscall, "SAVE_CHECKPOINT") == 0) {
        void* datos = malloc(a->tamanio ? a->tamanio : 1);
        bool leido = leer_fragmentos(jid, a->frags, datos);
        t_res_storage rs = leido ? storage_guardar(a->nombre, datos, a->tamanio) : ST_ERROR;
        free(datos);
        if (!leido){
            error = "ERROR_LECTURA_MEMORIA";}
        else if (rs == ST_CAIDO){
            error = "STORAGE_NO_DISPONIBLE";}
        else if (rs == ST_ERROR){
            error = "FALTA_DE_ESPACIO_STORAGE";}
        

    } else if (strcmp(a->syscall, "LOAD_CHECKPOINT") == 0) {
        void* datos = NULL;
        uint32_t tam = 0;
        t_res_storage rs = storage_cargar(a->nombre, &datos, &tam);
        if (rs == ST_OK) {
            uint32_t n = tam < a->tamanio ? tam : a->tamanio;
            bool ok = escribir_fragmentos(jid, a->frags, datos, n);
            free(datos);
            if (!ok) error = "ERROR_ESCRITURA_MEMORIA";
        } else if (rs == ST_CAIDO) {
            error = "STORAGE_NO_DISPONIBLE";
        } else {
            error = "CHECKPOINT_INEXISTENTE";
        }

    } else if (strcmp(a->syscall, "DELETE_CHECKPOINT") == 0) {
        t_res_storage rs = storage_eliminar(a->nombre);   // si no existe (ST_ERROR) NO se finaliza el Job
        if (rs == ST_CAIDO) error = "STORAGE_NO_DISPONIBLE";
    }

    if (error == NULL) {
        desbloquear_job(a->job, a->frags);
    } else {
        if (a->frags) placa_deslockear(jid);
        finalizar_job(a->job, error);
    }

    if (a->frags) list_destroy_and_destroy_elements(a->frags, free);
    free(a->syscall);
    free(a->nombre);
    free(a);
    return NULL;
}

void atender_syscall_bloqueante(t_core* core, t_job* job, const char* linea,
                                uint32_t tamanio, t_list* frags) {
    char** partes = string_split((char*)linea, " ");
    uint32_t jid = job->contexto.jid;
    job->cant_syscalls++;
    log_info(logger, "## (%u) - Solicitó syscall: %s", jid, partes[0]);

    cambiar_estado(job, JOB_BLOCKED);
    liberar_core(core);                    // el Core queda libre para otro Job

        if (strcmp(partes[0], "LOAD_BATCH") == 0) {
        encolar_servicio(SERV_LOADER, job, partes[1], tamanio, frags);

    } else if (strcmp(partes[0], "LABEL") == 0) {
        encolar_servicio(SERV_LABELER, job, NULL, tamanio, frags);

    } else if (strcmp(partes[0], "REPORT") == 0) {
        encolar_servicio(SERV_LOGGER, job, NULL, tamanio, frags);

    } else if (strcmp(partes[0], "SAVE_CHECKPOINT") == 0 ||
               strcmp(partes[0], "LOAD_CHECKPOINT") == 0 ||
               strcmp(partes[0], "DELETE_CHECKPOINT") == 0) {

        t_args_checkpoint* a = calloc(1, sizeof(t_args_checkpoint));
        a->job     = job;
        a->syscall = strdup(partes[0]);
        a->nombre  = strdup(partes[1]);
        a->tamanio = tamanio;
        a->frags   = frags;

        pthread_t h;
        pthread_create(&h, NULL, hilo_checkpoint, a);   // un hilo por operacion: no traba al Core
        pthread_detach(h);

    } else {
        desbloquear_job(job, frags);
        if (frags) list_destroy_and_destroy_elements(frags, free);
    }
    string_array_destroy(partes);
}

// ------------------------------ PAGE FAULT ------------------------------

typedef struct {
    t_job*   job;
    uint32_t pagina;
} t_args_pf;

static void* hilo_page_fault(void* arg) {
    t_args_pf* a = arg;
    if (placa_cargar_pagina(a->job->contexto.jid, a->pagina)) {
        cambiar_estado(a->job, JOB_READY);
        sem_post(&sem_ready);
    } else {
        finalizar_job(a->job, "ERROR_PAGE_FAULT");
    }
    free(a);
    return NULL;
}

// El Core ya deslockeo las paginas por su cuenta al devolver el Job.
void atender_page_fault(t_core* core, t_job* job, uint32_t pagina) {
    job->cant_page_faults++;
    cambiar_estado(job, JOB_BLOCKED);
    liberar_core(core);

    t_args_pf* a = malloc(sizeof(t_args_pf));
    a->job = job;
    a->pagina = pagina;

    pthread_t h;
    pthread_create(&h, NULL, hilo_page_fault, a);       // la carga puede tardar (Offload): hilo aparte
    pthread_detach(h);
}
