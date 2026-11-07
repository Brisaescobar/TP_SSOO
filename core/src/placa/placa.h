#ifndef PLACA_H
#define PLACA_H

#include <core.h>

typedef enum {
    PLACA_OK = 0, 
    PLACA_PAGE_FAULT = 1, 
} t_resultado_marco; 

uint32_t placa_pedir_tam_pagina(void);
int placa_obtener_marco(uint32_t jid, uint32_t nro_pagina, uint32_t* marco);
void placa_leer(uint32_t jid, uint32_t dir_fisica, uint32_t tamanio, void* destino);
void placa_escribir(uint32_t jid, uint32_t dir_fisica, uint32_t tamanio, const void* datos);
void placa_deslockear_paginas(uint32_t jid);

#endif
