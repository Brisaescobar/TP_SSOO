#include <placa/placa.h>

static t_paquete* esperar_respuesta_placa(const char* operacion) {
    t_paquete* respuesta = recibir_paquete(placa);
    if(respuesta == NULL) {
        log_error(logger_core, "## Placa desconectada durante %s, finalizando core", operacion);
        exit(EXIT_FAILURE);
    }
    return respuesta;
}

uint32_t placa_pedir_tam_pagina(void) {
    enviar_paquete(crear_paquete(crear_buffer(0), OP_TAM_PAGINA), placa);

    t_paquete* respuesta = esperar_respuesta_placa("TAM_PAGINA");
    uint32_t tamanio = leer_uint32_buffer(respuesta->buffer);
    destruir_paquete(respuesta);
    return tamanio;
}

int placa_obtener_marco(uint32_t jid, uint32_t nro_pagina, uint32_t* marco) {
    t_buffer* buffer = crear_buffer(sizeof(uint32_t) * 2);
    agregar_uint32_a_buffer(buffer, jid);
    agregar_uint32_a_buffer(buffer, nro_pagina);
    enviar_paquete(crear_paquete(buffer, OP_OBTENER_MARCO), placa);

    t_paquete* respuesta = esperar_respuesta_placa("OBTENER_MARCO");
    int resultado; 
    if(respuesta->codigo_operacion == OP_PAGE_FAULT) {
        resultado = PLACA_PAGE_FAULT;
    } else {
        *marco = leer_uint32_buffer(respuesta->buffer);
        resultado = PLACA_OK;
    }

    destruir_paquete(respuesta);
    return resultado;
}

void placa_leer(uint32_t jid, uint32_t dir_fisica, uint32_t tamanio, void* destino) {
    t_buffer* buffer = crear_buffer(sizeof(uint32_t)*3);
    agregar_uint32_a_buffer(buffer, jid);
    agregar_uint32_a_buffer(buffer, dir_fisica);
    agregar_uint32_a_buffer(buffer, tamanio);
    enviar_paquete(crear_paquete(buffer, OP_LEER_MEMORIA), placa);

    t_paquete* respuesta = esperar_respuesta_placa("LEER_MEMORIA");

    if (respuesta->codigo_operacion != OP_OK
        || respuesta->buffer->size < sizeof(uint32_t) + tamanio) {
        log_error(logger_core, "## JID: %u - La Placa rechazo la lectura - Dirección Física: %u - Tamaño: %u",
                  jid, dir_fisica, tamanio);
        destruir_paquete(respuesta);
        exit(EXIT_FAILURE);
    }

    uint32_t longitud = leer_uint32_buffer(respuesta->buffer);
    if (longitud != tamanio) {
        log_error(logger_core, "## JID: %u - La Placa devolvio %u bytes y se pidieron %u", jid, longitud, tamanio);
        destruir_paquete(respuesta);
        exit(EXIT_FAILURE);
    }

    leer_buffer(respuesta->buffer, destino, tamanio);   // antes se descartaba la respuesta
    destruir_paquete(respuesta);
}

void placa_escribir(uint32_t jid, uint32_t dir_fisica, uint32_t tamanio, const void* datos) {
    t_buffer* buffer = crear_buffer(sizeof(uint32_t) * 3 + tamanio);
    agregar_uint32_a_buffer(buffer, jid);
    agregar_uint32_a_buffer(buffer, dir_fisica);
    agregar_uint32_a_buffer(buffer, tamanio);
    agregar_a_buffer(buffer, (void*)datos, tamanio);
    enviar_paquete(crear_paquete(buffer, OP_ESCRIBIR_MEMORIA), placa);

    t_paquete* respuesta = esperar_respuesta_placa("ESCRIBIR_MEMORIA");
    if (respuesta->codigo_operacion != OP_OK) {
        log_error(logger_core, "## JID: %u - La Placa rechazo la escritura - Dirección Física: %u - Tamaño: %u",
                  jid, dir_fisica, tamanio);
        destruir_paquete(respuesta);
        exit(EXIT_FAILURE);
    }
    destruir_paquete(respuesta);   
}

void placa_deslockear_paginas(uint32_t jid) {
    t_buffer* buffer = crear_buffer(sizeof(uint32_t));
    agregar_uint32_a_buffer(buffer, jid);
    enviar_paquete(crear_paquete(buffer, OP_DESLOCKEAR_PAGINAS), placa);

    destruir_paquete(esperar_respuesta_placa("DESLOCKEAR_PAGINAS"));
}
