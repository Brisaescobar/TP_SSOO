#ifndef INSTRUCCIONES_H_
#define INSTRUCCIONES_H_

#include <core.h>
#include <registros/registros.h>
#include <mmu/mmu.h>

// ----------------------------
//  CICLO DE INSTRUCCION
// ----------------------------

void ciclo_instruccion(void);
char* fetch(void);
void ejecutar_instruccion(char* instruccion);
int check_interrupt(void);

// ----------------------------
// DEVOLUCION DEL JOB AL PLANIFICADOR
// ----------------------------

void devolver_job_page_fault(uint32_t nro_pagina);

// ----------------------------
// SYSCALLS
// ----------------------------

void enviar_syscall(char* instruccion, uint32_t tamanio, t_list* fragmentos); //EXIT bloqueante devuelve el job
int  enviar_syscall_no_bloqueante(char* instruccion); //INIT_JOB espera la respuesta y sigue 

#endif