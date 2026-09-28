#include "instrucciones.h"

// ----------------------------
// FETCH
// ----------------------------

char* fetch (void) {
    log_info(logger_core, "## PID: %u FETCH - Program Counter: %u", 
    contexto_actual.pid, contexto_actual.registros_cpu.pc);

    t_buffer* buffer = crear_buffer(sizeof(uint32_t)*2);
    agregar_uint32_a_buffer(buffer, contexto_actual.pid);
    agregar_uint32_a_buffer(buffer, contexto_actual.registros_core.pc);

    t_paquete* paquete = crear_paquete(buffer, OP_FETCH_INSTRUCCION);
    enviar_paquete(paquete, conexion_memoria);

    t_paquete* respuesta = recibir_paquete(conexion_memoria);
    if (respuesta == NULL) {
        log_error(logger_core, "Error: Kernel memory no respondio el FETCH");
        return NULL;
    }
    
    char* instruccion = leer_string_buffer(respuesta -> buffer);
    destruir_paquete(respuesta);
    return instruccion;
}