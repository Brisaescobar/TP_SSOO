#include "instrucciones.h"
#include <commons/string.h>

// no se porque pero sin esto hay muchas variables en blanco

// ----------------------------
// CICLO DE INSTRUCCION
// ----------------------------

void ciclo_instruccion() {
    while(!desalojar) {
        
        uint32_t pc_anterior = contexto_actual.registros.pc;
        
        //FETCH
        char* instruccion = fetch(); 
        if(instruccion == NULL) {
            desalojar = 1; 
            break;
        }

        // DECODE y EXECUTE
        ejecutar_instruccion(instruccion);
        free(instruccion);

        if(!desalojar && contexto_actual.registros.pc == pc_anterior) {
            contexto_actual.registros.pc++;
        }

        // Check Interrupt
        /*if (hay_interrupcion){
            hay_interrupcion = 0;
            desalojar = 1;

            log_info(logger_core, "## (%u) - Desalojado por fin de quantum", contexto_actual.jid);
    
            //devuelvo job al planificador (INTERRUPCION); 
            t_buffer* buffer = crear_buffer(sizeof(uint32_t) + sizeof(uint8_t) + sizeof(t_registros_core));
            agregar_uint32_a_buffer(buffer, contexto_actual.jid);
            agregar_uint8_a_buffer(buffer, (uint8_t)FIN_QUANTUM);
            agregar_a_buffer(buffer, %contexto_actual.registros, sizeof(t_registros_core));
            enviar_paquete(crear_paquete(buffer, OP_DEVOLVER_JOB), fd_planificador);
        }*/
        //Check Interrupt
        if (!desalojar) check_interrupt();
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
    if (respuesta->codigo_operacion != OP_OK) {
        log_error(logger_core, "## JID: %u - Fetch fallido (PC %u)", contexto_actual.jid,
                  contexto_actual.registros.pc);
        destruir_paquete(respuesta);
        return NULL;
    }
    
    char* instruccion = leer_string_buffer(respuesta -> buffer);
    destruir_paquete(respuesta);
    return instruccion;
}

// ----------------------------
// ENVIAR SYSCALLS
// ----------------------------

//EXIT
void enviar_syscall(char* instruccion) {
    desalojar = 1; 
    contexto_actual.registros.pc++;

    log_info(logger_core, "## JID: %u - Solicito syscalls: %s", contexto_actual.jid, instruccion);
   
   // hay que serializar 

   uint8_t motivo = (strncmp(instruccion, "EXIT", 4) == 0) ? FINALIZO : BLOQUEADO;

   // JID - motivo - registros - largo del string - string de la instruccion
   t_buffer* buffer = crear_buffer(sizeof(uint32_t) + sizeof(uint8_t) + sizeof(t_registros_core)
                                    + sizeof(uint32_t) + strlen(instruccion) + 1);

    agregar_uint32_a_buffer(buffer, contexto_actual.jid);
    agregar_uint8_a_buffer(buffer, motivo);
    agregar_a_buffer(buffer, &contexto_actual.registros, sizeof(t_registros_core));
    agregar_string_a_buffer(buffer, instruccion); 

    enviar_paquete(crear_paquete(buffer, OP_DEVOLVER_JOB), planificador);

}

// INIT_JOB
void enviar_syscall_no_bloqueante(char* instruccion) {
    log_info(logger_core, "## JID: %u - Solicito syscalls: %s", contexto_actual.jid, instruccion);

    t_buffer* buffer = crear_buffer(sizeof(uint32_t) + sizeof(uint32_t) + strlen(instruccion) + 1);
    agregar_uint32_a_buffer(buffer, contexto_actual.jid);
    agregar_string_a_buffer(buffer, instruccion);
    enviar_paquete(crear_paquete(buffer, OP_SYSCALL), planificador);

    sem_wait(&sem_respuesta_syscall);
    if (!core_activo) desalojar = 1;
}

// ----------------------------
// EJECUTAR INSTRUCCION 
// ----------------------------

void ejecutar_instruccion(char* instruccion) {
    //DECODE
    char* linea = string_duplicate(instruccion);
    string_trim(&linea);
    char** partes = string_split(linea, " ");
    char* params = strchr(linea, ' ');

    log_info(logger_core, "## JID: %u - Ejecutando: %s - %s",
             contexto_actual.jid, partes[0], params ? params + 1 : "");
    
    //EXECUTE
    if (strcmp(partes[0], "NOOP") == 0) {
        // solo consume el ciclo
    } else if (strcmp(partes[0], "SET") == 0) {
        *obtener_registro(partes[1]) = resolver_valor(partes[2]);
    } else if (strcmp(partes[0], "SUM") == 0) {
        *obtener_registro(partes[1]) += resolver_valor(partes[2]);
    } else if (strcmp(partes[0], "SUB") == 0) {
        *obtener_registro(partes[1]) -= resolver_valor(partes[2]);
    } else if (strcmp(partes[0], "JNZ") == 0) {
        if (resolver_valor(partes[1]) != 0) {
            contexto_actual.registros.pc = resolver_valor(partes[2]);
        }
    } else if (strcmp(partes[0], "INIT_JOB") == 0){
        enviar_syscall_no_bloqueante(linea); //no bloquea por lo q el ciclo sigue
    } else if (strcmp(partes[0], "EXIT") == 0) {
        enviar_syscall(linea);   // devuelve el job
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

    desalojar = 1;
    log_info(logger_core, "## Interrupción recibida");

    //devuelvo job al planificador
    t_buffer* buffer = crear_buffer(sizeof(uint32_t) + sizeof(uint8_t) + sizeof(t_registros_core));
    agregar_uint32_a_buffer(buffer, contexto_actual.jid);
    agregar_uint8_a_buffer(buffer, (uint8_t)INTERRUPCION);
    agregar_a_buffer(buffer, &contexto_actual.registros, sizeof(t_registros_core));
    enviar_paquete(crear_paquete(buffer, OP_DEVOLVER_JOB), planificador);
    return 1;
}

