#include <mmu/mmu.h>
#include <placa/placa.h>

static uint32_t tam_pagina = 0;
static int paginas_lockeadas = 0; 

void mmu_inicializar (void) {
    tam_pagina = placa_pedir_tam_pagina();
    if(tam_pagina == 0) {
        log_error(logger_core, "## La placa informo un tamaño de pagina invalido (0)");
        exit(EXIT_FAILURE);
    }

    log_debug(logger_core, "## Tamaño de pagina: %u", tam_pagina);
}

int mmu_traducir(uint32_t dir_logica, uint32_t tamanio, t_list* fragmentos, uint32_t* pagina_fault) {
    uint32_t actual   = dir_logica;
    uint32_t restante = tamanio;

    while (restante > 0) {
        uint32_t nro_pagina     = actual / tam_pagina;
        uint32_t desplazamiento = actual % tam_pagina;

        // lo que entra en pag desde el desplaz
        uint32_t bytes = tam_pagina - desplazamiento;
        if (bytes > restante) bytes = restante;

        uint32_t marco;
        if (placa_obtener_marco(contexto_actual.jid, nro_pagina, &marco) == PLACA_PAGE_FAULT) {
            log_info(logger_core, "## JID: %u - Page Fault - Página: %u", contexto_actual.jid, nro_pagina);
            *pagina_fault = nro_pagina;
            return MMU_PAGE_FAULT;
        }
        paginas_lockeadas = 1; 

        t_fragmento* f = malloc(sizeof(t_fragmento));
        f->dir_fisica = marco * tam_pagina + desplazamiento;
        f->tamanio    = bytes;
        list_add(fragmentos, f);

        actual   += bytes;
        restante -= bytes;
    }
    return MMU_OK;
}


void mmu_leer(t_list* fragmentos, void* destino) {
    uint32_t escritos = 0;
    for (int i = 0; i < list_size(fragmentos); i++) {
        t_fragmento* fragmento = list_get(fragmentos, i);
            log_info(logger_core, "## JID: %u - Acción: Lectura - Direccion Fisica: %u - Tamaño: %u",
                contexto_actual.jid, fragmento->dir_fisica, fragmento->tamanio);

        placa_leer(contexto_actual.jid, fragmento->dir_fisica, fragmento->tamanio, (char*)destino + escritos);
        escritos += fragmento->tamanio;
    }
}


void mmu_escribir(t_list* fragmentos, const void* datos) {
    uint32_t enviados = 0;
    for (int i = 0; i < list_size(fragmentos); i++) {
        t_fragmento* fragmento = list_get(fragmentos, i);
        log_info(logger_core, "## JID: %u - Acción: Escritura - Dirección Física: %u - Tamaño: %u",
                 contexto_actual.jid, fragmento->dir_fisica, fragmento->tamanio);
        placa_escribir(contexto_actual.jid, fragmento->dir_fisica, fragmento->tamanio, (const char*)datos + enviados);
        enviados += fragmento->tamanio;
    }
}

void mmu_liberar_paginas(void) {
    if(!paginas_lockeadas) return;
    placa_deslockear_paginas(contexto_actual.jid);
    paginas_lockeadas = 0;
}

void mmu_ceder_paginas(void) {
    paginas_lockeadas = 0;
}