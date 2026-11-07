#include "solicitudes.h"
#include <utils/hello.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static t_log* logger;
static char ruta_volumen[256];
static t_layout layout;
 pthread_mutex_t mutex_fs = PTHREAD_MUTEX_INITIALIZER;

void solicitudes_init(t_log* l, const char* ruta, t_layout lay) {
    logger = l;
    strncpy(ruta_volumen, ruta, sizeof(ruta_volumen) - 1);
    layout = lay;
}

static void responder(int fd, t_cod_operacion cod, t_buffer* buffer) {
    t_paquete* p = crear_paquete(buffer, cod);
    enviar_paquete(p, fd);
}

static void guardar(int fd, t_buffer* b) {
    char* nombre = leer_string_buffer(b);
    uint32_t tamanio = leer_uint32_buffer(b);
    void* datos = malloc(tamanio ? tamanio : 1);
    leer_buffer(b, datos, tamanio);

    log_info(logger, "## Solicitud Guardar Checkpoint: %s", nombre);

    pthread_mutex_lock(&mutex_fs);
    int r = guardar_checkpoint(ruta_volumen, layout, nombre, datos, tamanio);
    pthread_mutex_unlock(&mutex_fs);

    if (r == 0) {
        log_info(logger, "## Guardado Checkpoint: %s - Tamaño: %u completada", nombre, tamanio);
        responder(fd, OP_OK, crear_buffer(0));
    } else if (r == -2) {
        log_error(logger, "## ERROR - Directorio lleno al intentar guardar: %s", nombre);
        responder(fd, OP_ERROR, crear_buffer(0));
    } else {
        log_error(logger, "## ERROR - Falta de espacio en FAT al intentar guardar: %s", nombre);
        responder(fd, OP_ERROR, crear_buffer(0));
    }
    free(datos);
    free(nombre);
}

static void cargar(int fd, t_buffer* b) {
    char* nombre = leer_string_buffer(b);
    log_info(logger, "## Solicitud Cargar Checkpoint: %s", nombre);

    t_entrada_dir e;
    int ok = 0;
    uint8_t* datos = NULL;

    pthread_mutex_lock(&mutex_fs);
    int idx = buscar_entrada(ruta_volumen, layout, nombre);
    if (idx >= 0 && leer_entrada_directorio(ruta_volumen, layout, idx, &e) == 0) {
        datos = malloc(e.tamanio ? e.tamanio : 1);
        ok = (leer_checkpoint(ruta_volumen, layout, nombre, e.tamanio, datos) >= 0);
    }
    pthread_mutex_unlock(&mutex_fs);

    if (ok) {
        t_buffer* resp = crear_buffer(sizeof(uint32_t) + e.tamanio);
        agregar_uint32_a_buffer(resp, e.tamanio);
        agregar_a_buffer(resp, datos, e.tamanio);
        log_info(logger, "## Carga Checkpoint: %s - Tamaño: %u completada", nombre, e.tamanio);
        responder(fd, OP_OK, resp);
    } else {
        responder(fd, OP_ERROR, crear_buffer(0));
    }
    free(datos);
    free(nombre);
}

static void eliminar(int fd, t_buffer* b) {
    char* nombre = leer_string_buffer(b);
    log_info(logger, "## Solicitud Eliminacion Checkpoint: %s", nombre);

    t_entrada_dir e;
    pthread_mutex_lock(&mutex_fs);
    int idx = buscar_entrada(ruta_volumen, layout, nombre);
    int ok = 0;
    if (idx >= 0 && leer_entrada_directorio(ruta_volumen, layout, idx, &e) == 0) {
        ok = (eliminar_checkpoint(ruta_volumen, layout, nombre) == 0);
    }
    pthread_mutex_unlock(&mutex_fs);

    if (ok) {
        log_info(logger, "## Eliminacion Checkpoint: %s - Tamaño: %u completada", nombre, e.tamanio);
        responder(fd, OP_OK, crear_buffer(0));
    } else {
        responder(fd, OP_ERROR, crear_buffer(0));
    }
    free(nombre);
}

void atender_planificador(int fd) {
    while (1) {
        t_paquete* p = recibir_paquete(fd);
        if (p == NULL) break;

        switch (p->codigo_operacion) {
            case OP_GUARDAR_CHECKPOINT:  guardar(fd, p->buffer);  break;
            case OP_CARGAR_CHECKPOINT:   cargar(fd, p->buffer);   break;
            case OP_ELIMINAR_CHECKPOINT: eliminar(fd, p->buffer); break;
            default: break;
        }
        destruir_paquete(p);
    }
    close(fd);
}
