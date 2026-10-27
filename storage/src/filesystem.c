#include "filesystem.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
t_layout calcular_layout(uint32_t tam_bloque, uint32_t cant_bloques, uint32_t bloques_directorio) {
    t_layout l;
    l.tam_bloque = tam_bloque;
    l.cant_bloques = cant_bloques;
    l.bloques_directorio = bloques_directorio;

    uint32_t bytes_fat = cant_bloques * sizeof(uint32_t);
    l.bloques_fat = (bytes_fat + tam_bloque - 1) / tam_bloque;

    l.inicio_fat = 1;
    l.inicio_directorio = l.inicio_fat + l.bloques_fat;
    l.inicio_datos = l.inicio_directorio + l.bloques_directorio;
    return l;
}
int formatear_volumen(const char* ruta, t_layout l) {
    FILE* f = fopen(ruta, "wb");
    if (f == NULL) return -1;

    // 1) Crear el archivo con el tamaño total, todo en ceros
    if (ftruncate(fileno(f), (off_t) l.cant_bloques * l.tam_bloque) != 0) {
        fclose(f);
        return -1;
    }

    // 2) Armar el bloque 0 (superbloque) en memoria
    uint8_t* bloque0 = calloc(1, l.tam_bloque);
    memcpy(bloque0, "FAT32_TRAIN", 11);
    memcpy(bloque0 + 11, &l.tam_bloque, 4);
    memcpy(bloque0 + 15, &l.cant_bloques, 4);
    memcpy(bloque0 + 19, &l.bloques_directorio, 4);

    // 3) Escribirlo al principio del archivo
    fseek(f, 0, SEEK_SET);
    fwrite(bloque0, 1, l.tam_bloque, f);
        // 4) Armar la tabla FAT en memoria
    uint32_t* fat = calloc(l.cant_bloques, sizeof(uint32_t));
    for (uint32_t i = 0; i < l.inicio_datos; i++) {
        fat[i] = 0x0FFFFFFE;   // bloque reservado
    }

    // 5) Escribirla donde empieza la FAT
    fseek(f, (long) l.inicio_fat * l.tam_bloque, SEEK_SET);
    fwrite(fat, sizeof(uint32_t), l.cant_bloques, f);
    free(fat);

    free(bloque0);
    fclose(f);
    return 0;
}

int leer_superbloque(const char* ruta, char firma[12], uint32_t* tam_bloque,
                     uint32_t* cant_bloques, uint32_t* bloques_directorio) {
    FILE* f = fopen(ruta, "rb");
    if (f == NULL) return -1;

    memset(firma, 0, 12);
    if (fread(firma, 1, 11, f) != 11 ||
        fread(tam_bloque, sizeof(uint32_t), 1, f) != 1 ||
        fread(cant_bloques, sizeof(uint32_t), 1, f) != 1 ||
        fread(bloques_directorio, sizeof(uint32_t), 1, f) != 1) {
        fclose(f);
        return -1;
    }

    fclose(f);
    return 0;
}

uint32_t cantidad_entradas_directorio(t_layout l) {
    return (l.bloques_directorio * l.tam_bloque) / TAM_ENTRADA_DIR;
}

int leer_entrada_directorio(const char* ruta, t_layout l, uint32_t indice, t_entrada_dir* entrada) {
    FILE* f = fopen(ruta, "rb");
    if (f == NULL) return -1;

    long posicion = (long) l.inicio_directorio * l.tam_bloque + (long) indice * TAM_ENTRADA_DIR;
    fseek(f, posicion, SEEK_SET);

    memset(entrada, 0, sizeof(t_entrada_dir));
    if (fread(&entrada->estado, 1, 1, f) != 1 ||
        fread(entrada->nombre, 1, 23, f) != 23 ||
        fread(&entrada->tamanio, sizeof(uint32_t), 1, f) != 1 ||
        fread(&entrada->primer_bloque, sizeof(uint32_t), 1, f) != 1) {
        fclose(f);
        return -1;
    }

    fclose(f);
    return 0;
}