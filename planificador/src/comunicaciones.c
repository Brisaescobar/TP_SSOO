#include "planificador.h"

// Todas las operaciones son pedido/respuesta sobre UN socket por modulo.
// Como varios hilos del planificador usan el mismo socket, se serializan con un mutex.

static t_paquete* rpc(int fd, pthread_mutex_t* mutex, t_paquete* pedido) {
    pthread_mutex_lock(mutex);
    enviar_paquete(pedido, fd);              // enviar_paquete destruye el paquete
    t_paquete* r = recibir_paquete(fd);
    pthread_mutex_unlock(mutex);
    return r;
}

// Devuelve true si la respuesta fue OP_OK y libera el paquete
static bool respuesta_ok(t_paquete* r) {
    bool ok = (r != NULL && r->codigo_operacion == OP_OK);
    if (r) destruir_paquete(r);
    return ok;
}

// ----------------------------- PLACA -----------------------------

bool placa_asignar(uint32_t jid, uint32_t tamanio, uint32_t* dir_logica) {
    t_buffer* b = crear_buffer(2 * sizeof(uint32_t));
    agregar_uint32_a_buffer(b, jid);
    agregar_uint32_a_buffer(b, tamanio);
    t_paquete* r = rpc(fd_placa, &mutex_placa, crear_paquete(b, OP_ASIGNAR_ESPACIO));

    if (r == NULL || r->codigo_operacion != OP_OK) {
        if (r) destruir_paquete(r);
        return false;
    }
    *dir_logica = leer_uint32_buffer(r->buffer);
    destruir_paquete(r);
    return true;
}

bool placa_liberar(uint32_t jid, uint32_t dir_logica) {
    t_buffer* b = crear_buffer(2 * sizeof(uint32_t));
    agregar_uint32_a_buffer(b, jid);
    agregar_uint32_a_buffer(b, dir_logica);
    return respuesta_ok(rpc(fd_placa, &mutex_placa, crear_paquete(b, OP_LIBERAR_ESPACIO)));
}

bool placa_cargar_pagina(uint32_t jid, uint32_t pagina) {
    t_buffer* b = crear_buffer(2 * sizeof(uint32_t));
    agregar_uint32_a_buffer(b, jid);
    agregar_uint32_a_buffer(b, pagina);
    return respuesta_ok(rpc(fd_placa, &mutex_placa, crear_paquete(b, OP_CARGAR_PAGINA)));
}

bool placa_leer(uint32_t jid, uint32_t dir_fisica, uint32_t tamanio, void* destino) {
    t_buffer* b = crear_buffer(3 * sizeof(uint32_t));
    agregar_uint32_a_buffer(b, jid);
    agregar_uint32_a_buffer(b, dir_fisica);
    agregar_uint32_a_buffer(b, tamanio);
    t_paquete* r = rpc(fd_placa, &mutex_placa, crear_paquete(b, OP_LEER_MEMORIA));

    if (r == NULL || r->codigo_operacion != OP_OK || r->buffer->size < sizeof(uint32_t) + tamanio) {
        if (r) destruir_paquete(r);
        return false;
    }
    uint32_t longitud = leer_uint32_buffer(r->buffer);
    if (longitud != tamanio) {
        destruir_paquete(r);
        return false;
    }
    leer_buffer(r->buffer, destino, tamanio);
    destruir_paquete(r);

    log_info(logger, "## (%u) - Lectura - Dirección Física: %u - Tamaño: %u",
             jid, dir_fisica, tamanio);
    return true;
}

bool placa_escribir(uint32_t jid, uint32_t dir_fisica, uint32_t tamanio, void* datos) {
    t_buffer* b = crear_buffer(3 * sizeof(uint32_t) + tamanio);
    agregar_uint32_a_buffer(b, jid);
    agregar_uint32_a_buffer(b, dir_fisica);
    agregar_uint32_a_buffer(b, tamanio);
    agregar_a_buffer(b, datos, tamanio);
    bool ok = respuesta_ok(rpc(fd_placa, &mutex_placa, crear_paquete(b, OP_ESCRIBIR_MEMORIA)));

    if (ok)
        log_info(logger, "## (%u) - Escritura - Dirección Física: %u - Tamaño: %u",
                 jid, dir_fisica, tamanio);
    return ok;
}

void placa_deslockear(uint32_t jid) {
    t_buffer* b = crear_buffer(sizeof(uint32_t));
    agregar_uint32_a_buffer(b, jid);
    respuesta_ok(rpc(fd_placa, &mutex_placa, crear_paquete(b, OP_DESLOCKEAR_PAGINAS)));
    log_info(logger, "## (%u) - Deslockeo de páginas", jid);
}

void placa_finalizar_job(uint32_t jid) {
    t_buffer* b = crear_buffer(sizeof(uint32_t));
    agregar_uint32_a_buffer(b, jid);
    respuesta_ok(rpc(fd_placa, &mutex_placa, crear_paquete(b, OP_FINALIZAR_JOB)));
}

// Lee de la memoria del Job todos los fragmentos, uno a continuación del otro.
bool leer_fragmentos(uint32_t jid, t_list* frags, void* destino) {
    uint32_t off = 0;
    for (int i = 0; i < list_size(frags); i++) {
        t_frag* f = list_get(frags, i);
        if (!placa_leer(jid, f->dir_fisica, f->tamanio, (char*)destino + off)) return false;
        off += f->tamanio;
    }
    return true;
}

// Escribe 'datos' repartiendolos en los fragmentos. Si los datos son menos que
// la suma de los fragmentos, el resto se completa con ceros.
bool escribir_fragmentos(uint32_t jid, t_list* frags, void* datos, uint32_t tam_datos) {
    uint32_t off = 0;
    for (int i = 0; i < list_size(frags); i++) {
        t_frag* f = list_get(frags, i);
        char* tmp = calloc(1, f->tamanio ? f->tamanio : 1);
        if (off < tam_datos) {
            uint32_t n = tam_datos - off;
            if (n > f->tamanio) n = f->tamanio;
            memcpy(tmp, (char*)datos + off, n);
        }
        bool ok = placa_escribir(jid, f->dir_fisica, f->tamanio, tmp);
        free(tmp);
        if (!ok) return false;
        off += f->tamanio;
    }
    return true;
}

// ---------------------------- STORAGE ----------------------------

bool storage_guardar(const char* nombre, void* datos, uint32_t tamanio) {
    t_buffer* b = crear_buffer(sizeof(uint32_t) + strlen(nombre) + 1 + sizeof(uint32_t) + tamanio);
    agregar_string_a_buffer(b, (char*)nombre);
    agregar_uint32_a_buffer(b, tamanio);
    agregar_a_buffer(b, datos, tamanio);
    return respuesta_ok(rpc(fd_storage, &mutex_storage, crear_paquete(b, OP_GUARDAR_CHECKPOINT)));
}

bool storage_cargar(const char* nombre, void** datos, uint32_t* tamanio) {
    t_buffer* b = crear_buffer(sizeof(uint32_t) + strlen(nombre) + 1);
    agregar_string_a_buffer(b, (char*)nombre);
    t_paquete* r = rpc(fd_storage, &mutex_storage, crear_paquete(b, OP_CARGAR_CHECKPOINT));

    if (r == NULL || r->codigo_operacion != OP_OK) {
        if (r) destruir_paquete(r);
        return false;
    }
    *tamanio = leer_uint32_buffer(r->buffer);
    *datos = malloc(*tamanio ? *tamanio : 1);
    leer_buffer(r->buffer, *datos, *tamanio);
    destruir_paquete(r);
    return true;
}

bool storage_eliminar(const char* nombre) {
    t_buffer* b = crear_buffer(sizeof(uint32_t) + strlen(nombre) + 1);
    agregar_string_a_buffer(b, (char*)nombre);
    return respuesta_ok(rpc(fd_storage, &mutex_storage, crear_paquete(b, OP_ELIMINAR_CHECKPOINT)));
}
