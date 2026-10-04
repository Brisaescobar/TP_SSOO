#ifndef INSTRUCCIONES_H_
#define INSTRUCCIONES_H_

#include ".../core.h"
#include "../registros/registros.h"

// ----------------------------
//  CICLO DE INSTRUCCION
// ----------------------------

void ciclo_instruccion(void);
char* fetch(void);
void ejecutar_instruccion(char* instruccion);

// ----------------------------
// SYSCALLS
// ----------------------------

void enviar_syscall(char* instruccion);


// ----------------------------
// REGISTROS
// ----------------------------

uint32_t* obtener_registro(const char* nombre);
uint32_t  resolver_valor(const char* token);


#endif