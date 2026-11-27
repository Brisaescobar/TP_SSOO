#include "filesystem.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include "journal.h"
#include <stdbool.h>
#include <commons/collections/list.h>
static t_log* logger = NULL;
static uint32_t retardo_bloque_ms = 0;

static void log_acceso_fat(uint32_t entrada, uint32_t valor) {
    if (logger != NULL) {
        log_info(logger, "## Acceso FAT - Entrada: %u - Valor: 0x%X", entrada, valor);
    }
}

static void acceso_bloque(const char* nombre, uint32_t bloque) {
    if (logger != NULL) {
        log_info(logger, "## Acceso Bloque - Checkpoint: %s - Bloque: %u", nombre, bloque);
    }
    usleep(retardo_bloque_ms * 1000);
}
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
    usleep(retardo_bloque_ms * 1000);   // acceso al directorio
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

int leer_fat(const char* ruta, t_layout l, uint32_t** fat) {
    FILE* f = fopen(ruta, "rb");
    if (f == NULL) return -1;
    usleep(retardo_bloque_ms * 1000);   // acceso a la FAT
    *fat = malloc(l.cant_bloques * sizeof(uint32_t));
    if (*fat == NULL) {
        fclose(f);
        return -1;
    }

    fseek(f, (long)l.inicio_fat * l.tam_bloque, SEEK_SET);
    size_t leidos = fread(*fat, sizeof(uint32_t), l.cant_bloques, f);
    fclose(f);

    if (leidos != l.cant_bloques) {
        free(*fat);
        *fat = NULL;
        return -1;
    }
    return 0;
}
uint32_t buscar_bloque_libre(const uint32_t* fat, t_layout l) {
    for (uint32_t i = l.inicio_datos; i < l.cant_bloques; i++) {
        if (fat[i] == FAT_LIBRE) {
            return i;
        }
    }
    return 0;
}
int escribir_fat(const char* ruta, t_layout l, const uint32_t* fat) {
    FILE* f = fopen(ruta, "r+b");
    if (f == NULL) return -1;
    usleep(retardo_bloque_ms * 1000);   // acceso a la FAT
    fseek(f, (long)l.inicio_fat * l.tam_bloque, SEEK_SET);
    size_t escritos = fwrite(fat, sizeof(uint32_t), l.cant_bloques, f);
    fflush(f);
    fclose(f);

    return (escritos == l.cant_bloques) ? 0 : -1;
}

int escribir_bloque(const char* ruta, t_layout l, uint32_t bloque, const void* datos, uint32_t cantidad) {
    if (cantidad > l.tam_bloque) return -1;

    FILE* f = fopen(ruta, "r+b");
    if (f == NULL) return -1;

    char* buffer = calloc(1, l.tam_bloque);
    memcpy(buffer, datos, cantidad);

    fseek(f, (long)bloque * l.tam_bloque, SEEK_SET);
    size_t escritos = fwrite(buffer, 1, l.tam_bloque, f);
    fflush(f);

    free(buffer);
    fclose(f);
    return (escritos == l.tam_bloque) ? 0 : -1;
}
int buscar_entrada(const char* ruta, t_layout l, const char* nombre) {
    uint32_t total = cantidad_entradas_directorio(l);
    for (uint32_t i = 0; i < total; i++) {
        t_entrada_dir e;
        if (leer_entrada_directorio(ruta, l, i, &e) != 0) return -1;
        if (e.estado && strncmp(e.nombre, nombre, 23) == 0) {
            return (int)i;
        }
    }
    return -1;
}

int buscar_entrada_libre(const char* ruta, t_layout l) {
    uint32_t total = cantidad_entradas_directorio(l);
    for (uint32_t i = 0; i < total; i++) {
        t_entrada_dir e;
        if (leer_entrada_directorio(ruta, l, i, &e) != 0) return -1;
        if (!e.estado) {
            return (int)i;
        }
    }
    return -1;
}

int escribir_entrada_directorio(const char* ruta, t_layout l, uint32_t indice, const t_entrada_dir* entrada) {
    FILE* f = fopen(ruta, "r+b");
    if (f == NULL) return -1;
    usleep(retardo_bloque_ms * 1000);   // acceso al directorio
    char buf[TAM_ENTRADA_DIR] = {0};
    buf[0] = entrada->estado;
    strncpy(buf + 1, entrada->nombre, 23);
    memcpy(buf + 24, &entrada->tamanio, sizeof(uint32_t));
    memcpy(buf + 28, &entrada->primer_bloque, sizeof(uint32_t));

    fseek(f, (long)l.inicio_directorio * l.tam_bloque + (long)indice * TAM_ENTRADA_DIR, SEEK_SET);
    size_t escritos = fwrite(buf, 1, TAM_ENTRADA_DIR, f);
    fflush(f);
    fclose(f);

    return (escritos == TAM_ENTRADA_DIR) ? 0 : -1;
}
void liberar_cadena(uint32_t* fat, t_layout l, uint32_t primer_bloque) {
    uint32_t actual = primer_bloque;
    while (actual >= l.inicio_datos && actual < l.cant_bloques) {
        uint32_t siguiente = fat[actual];
        fat[actual] = FAT_LIBRE;
                   log_acceso_fat(actual, FAT_LIBRE);
        actual = siguiente;
    }
}
static void anotar_write(uint32_t id, uint32_t bloque, const uint8_t* datos, uint32_t n) {
    char* linea = malloc(64 + n * 2 + 1);
    int pos = sprintf(linea, "OP_WRITE: Bloque 0x%08X - Contenido: ", bloque);
    for (uint32_t k = 0; k < n; k++) {
        pos += sprintf(linea + pos, "%02X", datos[k]);
    }
    journal_modificacion(id, linea);
    free(linea);
}
int guardar_checkpoint(const char* ruta, t_layout l, const char* nombre, const void* datos, uint32_t tamanio) {
    uint32_t* fat = NULL;
    if (leer_fat(ruta, l, &fat) != 0) return -1;
    uint32_t* fat_original = malloc(l.cant_bloques * sizeof(uint32_t));
    memcpy(fat_original, fat, l.cant_bloques * sizeof(uint32_t));
    int indice = buscar_entrada(ruta, l, nombre);
    if (indice >= 0) {
        t_entrada_dir vieja;
        leer_entrada_directorio(ruta, l, indice, &vieja);
        liberar_cadena(fat, l, vieja.primer_bloque);
    } else {
        indice = buscar_entrada_libre(ruta, l);
        if (indice < 0) {
            free(fat_original);
            free(fat);
            return -2;
        }
    }

    uint32_t necesarios = (tamanio + l.tam_bloque - 1) / l.tam_bloque;
    if (necesarios == 0) necesarios = 1;
    uint32_t* bloques = malloc(necesarios * sizeof(uint32_t));
    uint32_t primer = 0;
    uint32_t anterior = 0;
    for (uint32_t i = 0; i < necesarios; i++) {
        uint32_t b = buscar_bloque_libre(fat, l);
        if (b == 0) {
            free(bloques);
            free(fat_original);
            free(fat);
            return -1;
        }
        fat[b] = FAT_FIN;
                   log_acceso_fat(b, FAT_FIN);
        if (anterior == 0) {
            primer = b;
        } else {
            fat[anterior] = b;
                           log_acceso_fat(anterior, b);
        }
        anterior = b;
        bloques[i] = b;
    }


    t_entrada_dir e;
    memset(&e, 0, sizeof(e));
    e.estado = 1;
    strncpy(e.nombre, nombre, 23);
    e.tamanio = tamanio;
    e.primer_bloque = primer;
    uint32_t id = journal_iniciar_asiento();
    char linea[160];

    snprintf(linea, sizeof(linea), "OP_DIR: Directorio %d - Checkpoint \"%s\" - Tamaño %u - Bloque Inicial 0x%08X",
             indice, e.nombre, e.tamanio, e.primer_bloque);
    journal_modificacion(id, linea);

    for (uint32_t i = 0; i < l.cant_bloques; i++) {
        if (fat[i] != fat_original[i]) {
            snprintf(linea, sizeof(linea), "OP_FAT: Entrada 0x%08X -> Valor 0x%08X", i, fat[i]);
            journal_modificacion(id, linea);
        }
    }
    free(fat_original);

    for (uint32_t i = 0; i < necesarios; i++) {
        uint32_t offset = i * l.tam_bloque;
        uint32_t resto = tamanio - offset;
        uint32_t n = (resto < l.tam_bloque) ? resto : l.tam_bloque;
        anotar_write(id, bloques[i], (const uint8_t*)datos + offset, n);
    }

    journal_marca(id, "COMMIT");
    for (uint32_t i = 0; i < necesarios; i++) {
        uint32_t offset = i * l.tam_bloque;
        uint32_t resto = tamanio - offset;
        uint32_t n = (resto < l.tam_bloque) ? resto : l.tam_bloque;
        acceso_bloque(nombre, bloques[i]);
        escribir_bloque(ruta, l, bloques[i], (const char*)datos + offset, n);
    }
    free(bloques);

    escribir_fat(ruta, l, fat);
    free(fat);
    int r = escribir_entrada_directorio(ruta, l, indice, &e);
    journal_marca(id, "APPLIED");
    return r;
}
int leer_bloque(const char* ruta, t_layout l, uint32_t bloque, void* salida, uint32_t cantidad) {
    if (cantidad > l.tam_bloque) return -1;

    FILE* f = fopen(ruta, "rb");
    if (f == NULL) return -1;

    fseek(f, (long)bloque * l.tam_bloque, SEEK_SET);
    size_t leidos = fread(salida, 1, cantidad, f);
    fclose(f);

    return (leidos == cantidad) ? 0 : -1;
}

int leer_checkpoint(const char* ruta, t_layout l, const char* nombre, uint32_t cantidad, uint8_t* salida) {
    int indice = buscar_entrada(ruta, l, nombre);
    if (indice < 0) return -1;

    t_entrada_dir e;
    if (leer_entrada_directorio(ruta, l, indice, &e) != 0) return -1;
    if (cantidad > e.tamanio) cantidad = e.tamanio;

    uint32_t* fat = NULL;
    if (leer_fat(ruta, l, &fat) != 0) return -1;

    uint32_t actual = e.primer_bloque;
    uint32_t leidos = 0;
    while (leidos < cantidad && actual >= l.inicio_datos && actual < l.cant_bloques) {
        uint32_t resto = cantidad - leidos;
        uint32_t n = (resto < l.tam_bloque) ? resto : l.tam_bloque;
                   acceso_bloque(nombre, actual);
        if (leer_bloque(ruta, l, actual, salida + leidos, n) != 0) {
            free(fat);
            return -1;
        }
        leidos += n;
                  uint32_t siguiente = fat[actual];
           log_acceso_fat(actual, siguiente);
           actual = siguiente; 
    }

    free(fat);
    return (int)leidos;
}
int eliminar_checkpoint(const char* ruta, t_layout l, const char* nombre) {
    int indice = buscar_entrada(ruta, l, nombre);
    if (indice < 0) return -1;

    t_entrada_dir e;
    if (leer_entrada_directorio(ruta, l, indice, &e) != 0) return -1;

    uint32_t* fat = NULL;
    if (leer_fat(ruta, l, &fat) != 0) return -1;
    uint32_t* fat_original = malloc(l.cant_bloques * sizeof(uint32_t));
    memcpy(fat_original, fat, l.cant_bloques * sizeof(uint32_t));
    liberar_cadena(fat, l, e.primer_bloque);
    uint32_t id = journal_iniciar_asiento();
    char linea[160];
    snprintf(linea, sizeof(linea), "OP_DIR: Directorio %d - Checkpoint \"\" - Tamaño 0 - Bloque Inicial 0x00000000", indice);
    journal_modificacion(id, linea);
    for (uint32_t i = 0; i < l.cant_bloques; i++) {
        if (fat[i] != fat_original[i]) {
            snprintf(linea, sizeof(linea), "OP_FAT: Entrada 0x%08X -> Valor 0x%08X", i, fat[i]);
            journal_modificacion(id, linea);
        }
    }
    free(fat_original);
    journal_marca(id, "COMMIT");
    int resultado = escribir_fat(ruta, l, fat);
    free(fat);
    if (resultado != 0) return -1;

    t_entrada_dir vacia;
    memset(&vacia, 0, sizeof(vacia));
    int r = escribir_entrada_directorio(ruta, l, indice, &vacia);
    journal_marca(id, "APPLIED");
    return r;
}
void filesystem_set_logger(t_log* logger_externo) {
    logger = logger_externo;
}
void filesystem_set_retardo_bloque(uint32_t ms) {
    retardo_bloque_ms = ms;
}
static void aplicar_linea(const char* ruta, t_layout l, uint32_t* fat, const char* linea) {
    uint32_t a, b;
    if (sscanf(linea, "OP_FAT: Entrada 0x%X -> Valor 0x%X", &a, &b) == 2) {
        fat[a] = b;
    } else if (sscanf(linea, "OP_WRITE: Bloque 0x%X", &a) == 1) {
        const char* hex = strstr(linea, "Contenido: ") + 11;
        uint32_t n = strlen(hex) / 2;
        uint8_t* datos = malloc(n ? n : 1);
        for (uint32_t k = 0; k < n; k++) {
            sscanf(hex + 2 * k, "%2hhX", &datos[k]);
        }
        escribir_bloque(ruta, l, a, datos, n);
        free(datos);
    } else if (strncmp(linea, "OP_DIR:", 7) == 0) {
        int indice;
        sscanf(linea, "OP_DIR: Directorio %d", &indice);
        t_entrada_dir e;
        memset(&e, 0, sizeof(e));
        const char* q1 = strchr(linea, '"');
        const char* q2 = q1 ? strchr(q1 + 1, '"') : NULL;
        if (q1 && q2 && q2 > q1 + 1) {
            uint32_t largo = q2 - q1 - 1;
            e.estado = 1;
            memcpy(e.nombre, q1 + 1, largo > 23 ? 23 : largo);
            sscanf(strstr(q2, "Tama"), "%*s %u", &e.tamanio);
            sscanf(strstr(q2, "0x"), "0x%X", &e.primer_bloque);
        }
        escribir_entrada_directorio(ruta, l, indice, &e);
    }
}
static void aplicar_asiento(const char* ruta, t_layout l, t_list* lineas) {
    uint32_t* fat = NULL;
    if (leer_fat(ruta, l, &fat) != 0) return;
    for (int i = 0; i < list_size(lineas); i++) {
        aplicar_linea(ruta, l, fat, list_get(lineas, i));
    }
    escribir_fat(ruta, l, fat);
    free(fat);
}
void filesystem_recuperar(const char* ruta, t_layout l, t_log* log) {
    FILE* f = fopen(journal_ruta(), "r");
    if (f == NULL) return;

    t_list* lineas = list_create();
    uint32_t id = 0, x;
    bool hay_asiento = false, commit = false, applied = false;
    char* linea = NULL;
    size_t cap = 0;

    while (true) {
        bool fin = (getline(&linea, &cap, f) == -1);
        uint32_t nuevo;
        if (fin || sscanf(linea, "RECORD_STARTED: %u", &nuevo) == 1) {
            if (hay_asiento) {
                if (commit && !applied) {
                    aplicar_asiento(ruta, l, lineas);
                    journal_marca(id, "APPLIED");
                    log_info(log, "## Recuperación - Asiento: %u - APLICADO", id);
                } else {
                    log_info(log, "## Recuperación - Asiento: %u - DESCARTADO", id);
                }
                list_clean_and_destroy_elements(lineas, free);
            }
            if (fin) break;
            id = nuevo;
            hay_asiento = true;
            commit = false;
            applied = false;
            continue;
        }
        linea[strcspn(linea, "\n")] = '\0';
        if (sscanf(linea, "RECORD_COMMITED %u", &x) == 1) {
            if (x == id) commit = true;
        } else if (sscanf(linea, "RECORD_APPLIED %u", &x) == 1) {
            if (x == id) applied = true;
        } else if (hay_asiento) {
            list_add(lineas, strdup(linea));
        }
    }

    free(linea);
    fclose(f);
    list_destroy(lineas);
}
