#include "instrucciones.h"
#include <commons/string.h>

// no se porque pero sin esto hay muchas variables en blanco

// ----------------------------
// CICLO DE INSTRUCCION
// ----------------------------

void ciclo_instruccion() {
    while(!desalojar) {
        
        uint32_t pc_anterior = contexto_actual.registros_cpu.pc;
        
        //FETCH
        char* instruccion = fetch(); 
        if(instruccion == NULL) {
            desalojar = 1: 
            break;
        }

        // DECODE y EXECUTE
        ejecutar_instruccion(instruccion);
        free(instruccion);

        if(!desalojar && contexto_actual.registros.pc == pc_anterior) {
            contexto_actual.registros.pc++;
        }

        // Check Interrupt
        if (hay_interrupcion){
            hay_interrupcion = 0;
            desalojar = 1;

            log_info(logger_core, "## (%u) - Desalojado por fin de quantum", contexto_actual.jid);
    
            //devuelvo job al planificador (INTERRUPCION); 
            t_buffer* buffer = crear_buffer(sizeof(uint32_t) + sizeof(uint8_t) + sizeof(t_registros_core));
            agregar_uint32_a_buffer(buffer, contexto_actual.jid);
            agregar_uint8_a_buffer(buffer, (uint8_t)FIN_QUANTUM);
            agregar_a_buffer(buffer, %contexto_actual.registros, sizeof(t_registros_core));
            enviar_paquete(crear_paquete(buffer, OP_DEVOLVER_JOB), fd_planificador);
        }
    }
}

// ----------------------------
// OBTENER REGISTRO
// ----------------------------
uint32_t* obtener_registro(const char* nombre) {
    if (strcmp(nombre, "PC") == 0) return &contexto_actual.registros.pc;
    if (strcmp(nombre, "P0") == 0) return &contexto_actual.registros.p0;
    if (strcmp(nombre, "P1") == 0) return &contexto_actual.registros.p1;
    if (strcmp(nombre, "P2") == 0) return &contexto_actual.registros.p2;
    if (strcmp(nombre, "P3") == 0) return &contexto_actual.registros.p3;
    if (strcmp(nombre, "P4") == 0) return &contexto_actual.registros.p4;
    if (strcmp(nombre, "P5") == 0) return &contexto_actual.registros.p5;
    if (strcmp(nombre, "AX") == 0) return &contexto_actual.registros.ax;
    if (strcmp(nombre, "BX") == 0) return &contexto_actual.registros.bx;
    if (strcmp(nombre, "CX") == 0) return &contexto_actual.registros.cx;
    if (strcmp(nombre, "DX") == 0) return &contexto_actual.registros.dx;
    if (strcmp(nombre, "E1") == 0) return &contexto_actual.registros.e1;
    if (strcmp(nombre, "E2") == 0) return &contexto_actual.registros.e2;
    if (strcmp(nombre, "E3") == 0) return &contexto_actual.registros.e3;
    return NULL;
}

uint32_t resolver_valor (const char* token) {
    uint32_t* ptr = obtener_registro(token); 
    if (ptr != NULL) return *ptr;
    return (uint32_t) atoi (token);
}

// ----------------------------
// FETCH
// ----------------------------

char* fetch (void) {
    log_info(logger_core, "## JID: %u FETCH - Program Counter: %u", 
    contexto_actual.jid, contexto_actual.registros_cpu.pc);

    t_buffer* buffer = crear_buffer(sizeof(uint32_t)*2);
    agregar_uint32_a_buffer(buffer, contexto_actual.jid);
    agregar_uint32_a_buffer(buffer, contexto_actual.registros_core.pc);

    enviar_paquete(crear_paquete(buffer, OP_FETCH_INSTRUCCION), fd_placa);

    t_paquete* respuesta = recibir_paquete(fd_placa);
    if (respuesta == NULL) {
        log_error(logger_core, "## JID: %u - Error: no respondio el FETCH", contexto_actual.jid);
        return NULL;
    }
    
    char* instruccion = leer_string_buffer(respuesta -> buffer);
    destruir_paquete(respuesta);
    return instruccion;
}

// ----------------------------
// ENVIAR SYSCALLS
// ----------------------------

void enviar_syscall(char* instruccion) {
    desalojar = 1; 
    log_info(logger_core, "## JID: %u - Solicito syscalls: %s", contexto_actual.jid, instruccion);
   
   // hay que serializar 
   // JID - motivo - registros - largo del string - string de la instruccion

    agregar_uint32_a_buffer(buffer, contexto_actual.jid);
    agregar_uint8_a_buffer(buffer,  (uint8_t)BLOQUEADO);
    agregar_a_buffer(buffer, &contexto_actual.registros, sizeof(t_registros_core));
    agregar_string_a_buffer(buffer, instruccion); 

    enviar_paquete(crear_paquete(buffer, OP_DEVOLVER_JOB), fd_planificador);

}

// ----------------------------
// EJECUTAR INSTRUCCION 
// ----------------------------

// hacer ...

