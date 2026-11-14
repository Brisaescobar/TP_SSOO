#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <readline/readline.h>
#include <readline/history.h>
#include <commons/string.h>
#include "consola.h"
#include <ctype.h>
#include <stdint.h>
#include "solicitudes.h"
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
static int hex_a_bytes(const char* hex, uint8_t* salida, int max_bytes) {
    size_t len = strlen(hex);
    if (len == 0 || len % 2 != 0 || len / 2 > (size_t)max_bytes) return -1;

    for (size_t i = 0; i < len; i++) {
        if (!isxdigit((unsigned char)hex[i])) return -1;
    }
    for (size_t i = 0; i < len / 2; i++) {
        char par[3] = { hex[2 * i], hex[2 * i + 1], '\0' };
        salida[i] = (uint8_t)strtol(par, NULL, 16);
    }
    return (int)(len / 2);
}

static void comando_write(const char* ruta, t_layout layout, const char* nombre, const char* hex) {
    if (strlen(nombre) > 23) {
        printf("Nombre demasiado largo (maximo 23 caracteres)\n");
        return;
    }

    uint8_t datos[20];
    int cantidad = hex_a_bytes(hex, datos, 20);
    if (cantidad < 0) {
        printf("Contenido invalido: hexadecimal de cantidad par, hasta 20 bytes\n");
        return;
    }
    pthread_mutex_lock(&mutex_fs);
    int r = guardar_checkpoint(ruta, layout, nombre, datos, cantidad);
    pthread_mutex_unlock(&mutex_fs);
    if (r == 0) {
        printf("OK: %s guardado (%d bytes)\n", nombre, cantidad);
    } else {
        printf("Error al guardar %s\n", nombre);
    }
}
static void comando_cat(const char* ruta, t_layout layout, const char* nombre, const char* cant_texto) {
    int cantidad = atoi(cant_texto);
    if (cantidad <= 0 || cantidad > 1048576) {
        printf("Cantidad de bytes invalida\n");
        return;
    }

    uint8_t* buffer = malloc(cantidad);
    int leidos = leer_checkpoint(ruta, layout, nombre, cantidad, buffer);
    if (leidos < 0) {
        printf("No existe el checkpoint %s\n", nombre);
    } else {
        for (int i = 0; i < leidos; i++) {
            printf("%02X", buffer[i]);
        }
        printf("\n");
    }
    free(buffer);
}
static void comando_rm(const char* ruta, t_layout layout, const char* nombre) {
    if (eliminar_checkpoint(ruta, layout, nombre) == 0) {
        printf("OK: %s eliminado\n", nombre);
    } else {
        printf("No existe el checkpoint %s\n", nombre);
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
                } else if (strcasecmp(partes[0], "WRITE") == 0) {
                    if (partes[1] == NULL || partes[2] == NULL) {
                        printf("Uso: WRITE <nombre> <hexa>\n");
                    } else {
                        comando_write(ruta_volumen, layout, partes[1], partes[2]);
                    }
                } else if (strcasecmp(partes[0], "CAT") == 0) {
                    if (partes[1] == NULL || partes[2] == NULL) {
                        printf("Uso: CAT <nombre> <cantBytes>\n");
                    } else {
                        comando_cat(ruta_volumen, layout, partes[1], partes[2]);
                    }
                } else if (strcasecmp(partes[0], "RM") == 0) {
                    if (partes[1] == NULL) {
                        printf("Uso: RM <nombre>\n");
                    } else {
                        comando_rm(ruta_volumen, layout, partes[1]);
                    }
                } else {
                    printf("Comando desconocido: %s\n", partes[0]);
                }
            }
            string_array_destroy(partes);
        }
        free(linea);
    }
}
