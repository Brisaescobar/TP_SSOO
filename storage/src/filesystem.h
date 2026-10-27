#ifndef FILESYSTEM_H
#define FILESYSTEM_H

#include <stdint.h>

typedef struct {
    uint32_t tam_bloque;
    uint32_t cant_bloques;
    uint32_t bloques_directorio;
    uint32_t bloques_fat;
    uint32_t inicio_fat;
    uint32_t inicio_directorio;
    uint32_t inicio_datos;
} t_layout;
#define TAM_ENTRADA_DIR 32

typedef struct {
    uint8_t estado;
    char nombre[24];
    uint32_t tamanio;
    uint32_t primer_bloque;
} t_entrada_dir;

t_layout calcular_layout(uint32_t tam_bloque, uint32_t cant_bloques, uint32_t bloques_directorio);
int formatear_volumen(const char* ruta, t_layout l);
int leer_superbloque(const char* ruta, char firma[12], uint32_t* tam_bloque,
                     uint32_t* cant_bloques, uint32_t* bloques_directorio);

                     uint32_t cantidad_entradas_directorio(t_layout l);
int leer_entrada_directorio(const char* ruta, t_layout l, uint32_t indice, t_entrada_dir* entrada);
#endif