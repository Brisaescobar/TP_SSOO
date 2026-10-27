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

void iniciar_consola(const char* ruta_volumen, t_layout layout) {
    (void) layout;   // lo vamos a usar en LS, CAT, WRITE y RM
    char* linea;

    while ((linea = readline("> ")) != NULL) {
        if (strlen(linea) > 0) {
            add_history(linea);
            char** partes = string_split(linea, " ");
            if (partes[0] != NULL) {
                if (strcasecmp(partes[0], "INFO") == 0) {
                    comando_info(ruta_volumen);
                } else {
                    printf("Comando desconocido: %s\n", partes[0]);
                }
            }
            string_array_destroy(partes);
        }
        free(linea);
    }
}