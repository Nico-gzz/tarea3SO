#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <time.h>

typedef enum {
    ASIG_CONTIGUA = 1,
    ASIG_ENLAZADA = 2,
    ASIG_INDEXADA = 3
} Mecanismo;

typedef struct {
    int id;
    int tam_kb;
    int tam_bytes;
    int num_bloques_datos;
    int bloque_inicio;
    int bloque_indice;
    int *bloques;
    bool activo;
} Archivo;

typedef struct {
    int tam_disco_mb;
    int tam_bloque_kb;
    int tam_bloque_bytes;
    int total_bloques;
    int bloques_libres;
    int *mapa_bloques;
    Mecanismo mecanismo;
    int min_archivo_kb;
    int max_archivo_kb;
} Disco;

static void limpiar_buffer(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF) {}
}

static bool leer_entero(const char *mensaje, int min, int max, int *salida) {
    int val;
    while (true) {
        printf("%s", mensaje);
        if (scanf("%d", &val) != 1) {
            if (feof(stdin)) return false;
            limpiar_buffer();
            printf("Entrada invalida. Ingrese un numero entero.\n");
            continue;
        }
        limpiar_buffer();
        if (val < min || val > max) {
            printf("Valor fuera de rango [%d - %d].\n", min, max);
            continue;
        }
        *salida = val;
        return true;
    }
}

static bool leer_mecanismo(Mecanismo *mec) {
    char buf[64];
    while (true) {
        printf("Mecanismo de asignacion (contigua / enlazada / indexada): ");
        if (scanf("%63s", buf) != 1) {
            if (feof(stdin)) return false;
            limpiar_buffer();
            continue;
        }
        limpiar_buffer();
        if (strcmp(buf, "contigua") == 0 || strcmp(buf, "1") == 0) {
            *mec = ASIG_CONTIGUA;
            return true;
        }
        if (strcmp(buf, "enlazada") == 0 || strcmp(buf, "2") == 0) {
            *mec = ASIG_ENLAZADA;
            return true;
        }
        if (strcmp(buf, "indexada") == 0 || strcmp(buf, "3") == 0) {
            *mec = ASIG_INDEXADA;
            return true;
        }
        printf("Opcion no valida. Escriba contigua, enlazada o indexada.\n");
    }
}

static bool inicializar_disco(Disco *d) {
    if (!leer_entero("Tamano del disco (MB) [1 - 10240]: ", 1, 10240, &d->tam_disco_mb)) return false;
    if (!leer_entero("Tamano de bloque (KB) [1 - 1024]: ", 1, 1024, &d->tam_bloque_kb)) return false;
    if (!leer_mecanismo(&d->mecanismo)) return false;

    int max_disco_kb = d->tam_disco_mb * 1024;
    if (d->tam_bloque_kb > max_disco_kb) {
        fprintf(stderr, "Error: El bloque no puede superar el tamano del disco.\n");
        return false;
    }

    if (!leer_entero("Tamano minimo de archivo (KB): ", 1, max_disco_kb, &d->min_archivo_kb)) return false;
    if (!leer_entero("Tamano maximo de archivo (KB): ", d->min_archivo_kb, max_disco_kb, &d->max_archivo_kb)) return false;

    d->tam_bloque_bytes = d->tam_bloque_kb * 1024;
    d->total_bloques = max_disco_kb / d->tam_bloque_kb;
    d->bloques_libres = d->total_bloques;

    d->mapa_bloques = malloc((size_t)d->total_bloques * sizeof(int));
    if (!d->mapa_bloques) {
        fprintf(stderr, "Error de asignacion de memoria.\n");
        return false;
    }

    for (int i = 0; i < d->total_bloques; i++) {
        d->mapa_bloques[i] = -1;
    }

    return true;
}

static void liberar_disco(Disco *d) {
    free(d->mapa_bloques);
    d->mapa_bloques = NULL;
}

int main(void) {
    srand((unsigned int)time(NULL));
    Disco disco;
    memset(&disco, 0, sizeof(Disco));

    if (!inicializar_disco(&disco)) {
        return 1;
    }

    printf("\nDisco inicializado: %d MB | Bloque: %d KB | Total bloques: %d\n",
           disco.tam_disco_mb, disco.tam_bloque_kb, disco.total_bloques);

    liberar_disco(&disco);
    return 0;
}