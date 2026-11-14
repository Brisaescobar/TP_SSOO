#include "instrucciones.h"
#include <commons/string.h>

static int pc_modificado = 0;

// ----------------------------
// CICLO DE INSTRUCCION
// ----------------------------

void ciclo_instruccion() {
    while(!desalojar) {

        //FETCH
        char* instruccion = fetch();
        if(instruccion == NULL) {
            desalojar = 1;
            break;
        }

        // DECODE y EXECUTE
        pc_modificado = 0;
        ejecutar_instruccion(instruccion);
        free(instruccion);

        if (!desalojar) {
            mmu_liberar_paginas();

            if (!pc_modificado) contexto_actual.registros.pc++;

            //Check Interrupt
            check_interrupt();
        }
    }
}

// ----------------------------
// FETCH
// ----------------------------

char* fetch (void) {
    log_info(logger_core, "## JID: %u - FETCH - Program Counter: %u",
            contexto_actual.jid, contexto_actual.registros.pc);

    t_buffer* buffer = crear_buffer(sizeof(uint32_t)*2);
    agregar_uint32_a_buffer(buffer, contexto_actual.jid);
    agregar_uint32_a_buffer(buffer, contexto_actual.registros.pc);

    enviar_paquete(crear_paquete(buffer, OP_FETCH_INSTRUCCION), placa);

    t_paquete* respuesta = recibir_paquete(placa);
    if (respuesta == NULL) {
        log_error(logger_core, "## JID: %u - Error: no respondio el FETCH", contexto_actual.jid);
        exit(EXIT_FAILURE);
    }

    char* instruccion = leer_string_buffer(respuesta -> buffer);
    destruir_paquete(respuesta);
    return instruccion;
}

// ----------------------------
// DEVOLVER EL JOB AL PLANIFICADOR
// ----------------------------

// INTERRUPCION / ERROR_SYSCALL: sin datos extra
static void devolver_job_simple(uint8_t motivo) {
    desalojar = 1;

    t_buffer* buffer = crear_buffer(sizeof(uint32_t) + sizeof(uint8_t) + sizeof(t_registros_core));
    agregar_uint32_a_buffer(buffer, contexto_actual.jid);
    agregar_uint8_a_buffer(buffer, motivo);
    agregar_a_buffer(buffer, &contexto_actual.registros, sizeof(t_registros_core));
    enviar_paquete(crear_paquete(buffer, OP_DEVOLVER_JOB), planificador);
}


void devolver_job_page_fault(uint32_t nro_pagina) {

    mmu_liberar_paginas();
    desalojar = 1;

    t_buffer* buffer = crear_buffer(sizeof(uint32_t) + sizeof(uint8_t) + sizeof(t_registros_core)
                                    + sizeof(uint32_t));
    agregar_uint32_a_buffer(buffer, contexto_actual.jid);
    agregar_uint8_a_buffer(buffer, (uint8_t)PAGE_FAULT);
    agregar_a_buffer(buffer, &contexto_actual.registros, sizeof(t_registros_core));
    agregar_uint32_a_buffer(buffer, nro_pagina);
    enviar_paquete(crear_paquete(buffer, OP_DEVOLVER_JOB), planificador);
}

// ----------------------------
// ENVIAR SYSCALLS
// ----------------------------

void enviar_syscall(char* instruccion, uint32_t tamanio, t_list* fragmentos) {
    desalojar = 1;
    contexto_actual.registros.pc++;

    log_info(logger_core, "## JID: %u - Solicito syscalls: %s", contexto_actual.jid, instruccion);

    uint8_t  motivo = (strncmp(instruccion, "EXIT", 4) == 0) ? FINALIZO : BLOQUEADO;
    uint32_t cantidad = fragmentos ? (uint32_t)list_size(fragmentos) : 0;

    t_buffer* buffer = crear_buffer(sizeof(uint32_t) + sizeof(uint8_t) + sizeof(t_registros_core)
                                    + sizeof(uint32_t) + strlen(instruccion) + 1
                                    + sizeof(uint32_t) + sizeof(uint32_t)
                                    + cantidad * sizeof(uint32_t) * 2);

    agregar_uint32_a_buffer(buffer, contexto_actual.jid);
    agregar_uint8_a_buffer(buffer, motivo);
    agregar_a_buffer(buffer, &contexto_actual.registros, sizeof(t_registros_core));
    agregar_string_a_buffer(buffer, instruccion);
    agregar_uint32_a_buffer(buffer, tamanio);
    agregar_uint32_a_buffer(buffer, cantidad);
    for (uint32_t i = 0; i < cantidad; i++) {
        t_fragmento* f = list_get(fragmentos, i);
        agregar_uint32_a_buffer(buffer, f->dir_fisica);
        agregar_uint32_a_buffer(buffer, f->tamanio);
    }

    enviar_paquete(crear_paquete(buffer, OP_DEVOLVER_JOB), planificador);
}

int enviar_syscall_no_bloqueante(char* instruccion) {
    log_info(logger_core, "## JID: %u - Solicito syscalls: %s", contexto_actual.jid, instruccion);

    t_buffer* buffer = crear_buffer(sizeof(uint32_t) + sizeof(uint32_t) + strlen(instruccion) + 1);
    agregar_uint32_a_buffer(buffer, contexto_actual.jid);
    agregar_string_a_buffer(buffer, instruccion);
    enviar_paquete(crear_paquete(buffer, OP_SYSCALL), planificador);

    sem_wait(&sem_respuesta_syscall);
    if (!core_activo) { desalojar = 1; return 0; }
    return respuestas_syscall_ok;
}

// ALLOC / FREE / INIT_JOB
static void syscall_no_bloqueante(char* instruccion) {
    if (!enviar_syscall_no_bloqueante(instruccion) && core_activo) {
        log_info(logger_core, "## JID: %u - Syscall rechazada: %s", contexto_actual.jid, instruccion);
        mmu_liberar_paginas();
        devolver_job_simple((uint8_t)ERROR_SYSCALL);
    }
}

static void syscall_con_memoria(char* linea, uint32_t dir_logica, uint32_t tamanio) {
    t_list* fragmentos = list_create();
    uint32_t pagina_fault;

    if (mmu_traducir(dir_logica, tamanio, fragmentos, &pagina_fault) == MMU_PAGE_FAULT) {
        list_destroy_and_destroy_elements(fragmentos, free);
        devolver_job_page_fault(pagina_fault);
        return;
    }

    enviar_syscall(linea, tamanio, fragmentos);
    mmu_ceder_paginas();
    list_destroy_and_destroy_elements(fragmentos, free);
}

// ----------------------------
// INSTRUCCIONES DE ENTRENAMIENTO
// ----------------------------

static void ejecutar_entrenamiento(char** partes) {
    t_registros_core* r = &contexto_actual.registros;
    uint32_t* e[3] = { &r->e1, &r->e2, &r->e3 };

    uint32_t  dir_logica[3];
    int       leer[3], escribir[3];
    uint32_t* acumulador = NULL;
    int       es_update = (strcmp(partes[0], "UPDATE") == 0);
    int       es_forward = (strcmp(partes[0], "FORWARD") == 0);

    dir_logica[0] = resolver_valor(partes[1]);
    dir_logica[1] = resolver_valor(partes[2]);
    dir_logica[2] = resolver_valor(partes[3]);

    if (es_update) {
        leer[0] = 1; leer[1] = 1; leer[2] = 1;
        escribir[0] = 0; escribir[1] = 1; escribir[2] = 1;
    } else {
        acumulador = obtener_registro(partes[4]);
        leer[0] = 1; leer[1] = 1; leer[2] = 0;
        escribir[0] = 0; escribir[1] = 0; escribir[2] = 1;
    }

    t_list* fragmentos[3] = { list_create(), list_create(), list_create() };
    uint32_t pagina_fault;
    for (int i = 0; i < 3; i++) {
        if (mmu_traducir(dir_logica[i], sizeof(uint32_t), fragmentos[i], &pagina_fault) == MMU_PAGE_FAULT) {
            for (int j = 0; j < 3; j++) list_destroy_and_destroy_elements(fragmentos[j], free);
            devolver_job_page_fault(pagina_fault);
            return;
        }
    }


    for (int i = 0; i < 3; i++) {
        if (leer[i]) mmu_leer(fragmentos[i], e[i]);
    }

    if (es_update) {
        r->e2 = (r->e2 + r->e1) / 2;
        r->e3 = r->e3 - r->e2;
    } else {
        if (es_forward) *acumulador = *acumulador + r->e1 * r->e2;
        else            *acumulador = *acumulador - r->e1 * r->e2;
        r->e3 = *acumulador;
    }

    for (int i = 0; i < 3; i++) {
        if (escribir[i]) mmu_escribir(fragmentos[i], e[i]);
    }

    for (int i = 0; i < 3; i++) list_destroy_and_destroy_elements(fragmentos[i], free);
}

// ----------------------------
// HELPERS
// ----------------------------
static char** tokenizar(const char* linea, int* cantidad) {
    char** tokens = calloc(strlen(linea) / 2 + 2, sizeof(char*));   // NULL-terminated (string_array_destroy)
    char* copia = strdup(linea);
    char* guardado = NULL;
    int n = 0;

    for (char* t = strtok_r(copia, " \t\r\n", &guardado); t != NULL; t = strtok_r(NULL, " \t\r\n", &guardado))
        tokens[n++] = strdup(t);

    free(copia);
    *cantidad = n;
    return tokens;
}

static int cantidad_argumentos(const char* op) {
    static const struct { const char* nombre; int args; } tabla[] = {
        {"NOOP", 0}, {"EXIT", 0},
        {"SET", 2}, {"SUM", 2}, {"SUB", 2}, {"JNZ", 2},
        {"FORWARD", 4}, {"BACKWARD", 4}, {"UPDATE", 3},
        {"INIT_JOB", 1}, {"ALLOC", 2}, {"FREE", 1},
        {"LOAD_BATCH", 3}, {"LABEL", 2}, {"REPORT", 2},
        {"SAVE_CHECKPOINT", 3}, {"LOAD_CHECKPOINT", 3}, {"DELETE_CHECKPOINT", 1},
    };
    for (size_t i = 0; i < sizeof(tabla) / sizeof(tabla[0]); i++)
        if (strcmp(op, tabla[i].nombre) == 0) return tabla[i].args;
    return -1;
}

// ----------------------------
// EJECUTAR INSTRUCCION
// ----------------------------

void ejecutar_instruccion(char* instruccion) {
    //DECODE
    int cant_tokens = 0;
    char** partes = tokenizar(instruccion, &cant_tokens);

    if (cant_tokens == 0) {
        string_array_destroy(partes);
        return;
    }

    char* linea = string_duplicate(partes[0]);
    for (int i = 1; i < cant_tokens; i++) string_append_with_format(&linea, " %s", partes[i]);

    int args_esperados = cantidad_argumentos(partes[0]);
    if (args_esperados < 0 || cant_tokens - 1 < args_esperados) {
        log_error(logger_core, "## JID: %u - Instruccion invalida: %s", contexto_actual.jid, linea);
        string_array_destroy(partes);
        free(linea);
        devolver_job_simple((uint8_t)ERROR_SYSCALL);
        return;
    }

    char* params = strchr(linea, ' ');

    log_info(logger_core, "## JID: %u - Ejecutando: %s - %s",
             contexto_actual.jid, partes[0], params ? params + 1 : "");

    uint32_t* pc = &contexto_actual.registros.pc;
    char* op = partes[0];

    //EXECUTE
    if (strcmp(op, "NOOP") == 0) {
    } else if (strcmp(op, "SET") == 0) {
        uint32_t* reg = obtener_registro(partes[1]);
        *reg = resolver_valor(partes[2]);
        if (reg == pc) pc_modificado = 1;
    } else if (strcmp(op, "SUM") == 0) {
        uint32_t* reg = obtener_registro(partes[1]);
        *reg += resolver_valor(partes[2]);
        if (reg == pc) pc_modificado = 1;
    } else if (strcmp(op, "SUB") == 0) {
        uint32_t* reg = obtener_registro(partes[1]);
        *reg -= resolver_valor(partes[2]);
        if (reg == pc) pc_modificado = 1;
    } else if (strcmp(op, "JNZ") == 0) {
        if (resolver_valor(partes[1]) != 0) {
            *pc = resolver_valor(partes[2]);
            pc_modificado = 1;
        }

    // ---- entrenamiento ----
    } else if (strcmp(op, "FORWARD") == 0 || strcmp(op, "BACKWARD") == 0 || strcmp(op, "UPDATE") == 0) {
        ejecutar_entrenamiento(partes);

    // ---- syscalls no bloqueantes ----
    } else if (strcmp(op, "INIT_JOB") == 0) {
        syscall_no_bloqueante(linea);
    } else if (strcmp(op, "ALLOC") == 0) {
        char* pedido = string_from_format("ALLOC %u", resolver_valor(partes[2]));
        syscall_no_bloqueante(pedido);
        free(pedido);
        if (!desalojar) *obtener_registro(partes[1]) = respuestas_syscall_valor; // direccion logica asignada
    } else if (strcmp(op, "FREE") == 0) {

        char* pedido = string_from_format("FREE %u", resolver_valor(partes[1]));
        syscall_no_bloqueante(pedido);
        free(pedido);

    } else if (strcmp(op, "LOAD_BATCH") == 0 || strcmp(op, "SAVE_CHECKPOINT") == 0
            || strcmp(op, "LOAD_CHECKPOINT") == 0) {
        syscall_con_memoria(linea, resolver_valor(partes[2]), resolver_valor(partes[3]));

    } else if (strcmp(op, "LABEL") == 0 || strcmp(op, "REPORT") == 0) {
        syscall_con_memoria(linea, resolver_valor(partes[1]), resolver_valor(partes[2]));

    } else if (strcmp(op, "DELETE_CHECKPOINT") == 0) {
        enviar_syscall(linea, 0, NULL);
    } else if (strcmp(op, "EXIT") == 0) {
        enviar_syscall(linea, 0, NULL);
    }

    string_array_destroy(partes);
    free(linea);
}

// ----------------------------
// CHECK INTERRUPT
// ----------------------------

int check_interrupt(void) {
    pthread_mutex_lock(&mutex_interrupcion);
    int interrumpido = hay_interrupcion && jid_interrupcion == contexto_actual.jid;
    hay_interrupcion = 0;
    pthread_mutex_unlock(&mutex_interrupcion);

    if (!interrumpido) return 0;

    log_info(logger_core, "## Interrupción recibida");
    devolver_job_simple((uint8_t)INTERRUPCION);
    return 1;
}