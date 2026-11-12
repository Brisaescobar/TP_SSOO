#ifndef FILESYSTEM_H
#define FILESYSTEM_H

#include <stdint.h>
#include <commons/log.h>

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
int leer_fat(const char* ruta, t_layout l, uint32_t** fat);
#define FAT_LIBRE 0x00000000
#define FAT_FIN   0x0FFFFFFF

uint32_t buscar_bloque_libre(const uint32_t* fat, t_layout l);
int escribir_fat(const char* ruta, t_layout l, const uint32_t* fat);
int escribir_bloque(const char* ruta, t_layout l, uint32_t bloque, const void* datos, uint32_t cantidad);
int buscar_entrada(const char* ruta, t_layout l, const char* nombre);
int buscar_entrada_libre(const char* ruta, t_layout l);
int escribir_entrada_directorio(const char* ruta, t_layout l, uint32_t indice, const t_entrada_dir* entrada);
void liberar_cadena(uint32_t* fat, t_layout l, uint32_t primer_bloque);
int guardar_checkpoint(const char* ruta, t_layout l, const char* nombre, const void* datos, uint32_t tamanio);
int leer_bloque(const char* ruta, t_layout l, uint32_t bloque, void* salida, uint32_t cantidad);
int leer_checkpoint(const char* ruta, t_layout l, const char* nombre, uint32_t cantidad, uint8_t* salida);
int eliminar_checkpoint(const char* ruta, t_layout l, const char* nombre);
void filesystem_set_logger(t_log* logger);
void filesystem_set_retardo_bloque(uint32_t ms);
void filesystem_recuperar(const char* ruta, t_layout l, t_log* log);
#endif
