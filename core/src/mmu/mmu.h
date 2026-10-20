#ifndef MMU_H
#define MMU_H

#include <core.h>

typedef enum {
    MMU_OK = 0,
    MMU_PAGE_FAULT = 1,
} t_resultado_mmu;

typedef struct {
    uint32_t dir_fisica;
    uint32_t tamanio;
} t_fragmento;

void mmu_inicializar(void);

int mmu_traducir(uint32_t dir_logica, uint32_t tamanio, t_list* t_fragmentos, uint32_t* pagina_fault);

void mmu_leer(t_list* fragmentos, void* destino);
void mmu_escribir(t_list* fragmentos, const void* datos);

void mmu_liberar_paginas(void);
void mmu_ceder_paginas(void);

#endif