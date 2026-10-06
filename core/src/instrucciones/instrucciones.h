#ifndef INSTRUCCIONES_H_
#define INSTRUCCIONES_H_

#include <core.h>
#include <registros/registros.h>

// ----------------------------
//  CICLO DE INSTRUCCION
// ----------------------------

void ciclo_instruccion(void);
char* fetch(void);
void ejecutar_instruccion(char* instruccion);
int check_interrupt(void);

// ----------------------------
// SYSCALLS
// ----------------------------

void enviar_syscall(char* instruccion); //EXIT bloqueante devuelve el job
void enviar_syscall_no_bloqueante(char* instruccion); //INIT_JOB espera la respuesta y sigue 

#endif