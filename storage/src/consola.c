#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <readline/readline.h>
#include <readline/history.h>
#include <commons/string.h>
#include "consola.h"

static void comando_info(const char* ruta_volumen) {
    char firma[12];
    uint32_t tam_bloque, cant_bloques, bloques_dir;

    if (leer_superbloque(ruta_volumen, firma, &tam_bloque, &cant_bloques, &bloques_dir) != 0) {
        printf("No se pudo leer el superbloque\n");
        return;
    }
    printf("Firma: %s\n", firma);
    printf("Tamaño de bloque: %u\n", tam_bloque);
    printf("Cantidad de bloques: %u\n", cant_bloques);
    printf("Bloques de directorio: %u\n", bloques_dir);
}
static void comando_ls(const char* ruta_volumen, t_layout layout) {
    uint32_t cantidad = cantidad_entradas_directorio(layout);

    for (uint32_t i = 0; i < cantidad; i++) {
        t_entrada_dir e;
        if (leer_entrada_directorio(ruta_volumen, layout, i, &e) != 0) {
            printf("Error al leer la entrada %u\n", i);
            return;
        }
        printf("[%u] Estado: %s - Nombre: \"%s\" - Tamaño: %u bytes - Primer bloque: %u\n",
               i, e.estado ? "OCUPADA" : "LIBRE", e.nombre, e.tamanio, e.primer_bloque);
    }
}
void iniciar_consola(const char* ruta_volumen, t_layout layout) {
    char* linea;

    while ((linea = readline("> ")) != NULL) {
        if (strlen(linea) > 0) {
            add_history(linea);
            char** partes = string_split(linea, " ");
            if (partes[0] != NULL) {
                if (strcasecmp(partes[0], "INFO") == 0) {
                    comando_info(ruta_volumen);
                } else if (strcasecmp(partes[0], "LS") == 0) {
                    comando_ls(ruta_volumen, layout);
                } else {
                    printf("Comando desconocido: %s\n", partes[0]);
                }
            }
            string_array_destroy(partes);
        }
        free(linea);
    }
}