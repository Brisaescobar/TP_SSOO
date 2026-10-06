#include <core.h>
#include <registros/registros.h>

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
    return (uint32_t) strtoul (token, NULL, 10);
}