#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
#include "disco.h"

static bool simulacion_activa(Disco *d) {
    pthread_mutex_lock(&d->lock);
    bool estado = d->activa;
    pthread_mutex_unlock(&d->lock);
    return estado;
}

static bool esperar_segundos(Disco *d, int segundos) {
    int ciclos = segundos * 10;
    struct timespec ts = {0, 100000000L};

    for (int i = 0; i < ciclos; i++) {
        if (!simulacion_activa(d)) return false;
        nanosleep(&ts, NULL);
    }
    return simulacion_activa(d);
}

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
        printf("Mecanismo de asignacion (1: contigua, 2: enlazada, 3: indexada): ");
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
        printf("Opcion no valida. Ingrese 1, 2, 3 o el nombre del mecanismo.\n");
    }
}

static void *hilo_creacion(void *arg) {
    Disco *d = (Disco *)arg;
    unsigned int seed = (unsigned int)time(NULL) ^ (unsigned int)(uintptr_t)pthread_self() ^ 1U;
    int tiempo = 0;

    while (simulacion_activa(d)) {
        pthread_mutex_lock(&d->lock);
        if (!d->activa) {
            pthread_mutex_unlock(&d->lock);
            break;
        }

        int rango = d->max_archivo_kb - d->min_archivo_kb + 1;
        int tam_kb = d->min_archivo_kb + (int)(rand_r(&seed) % (unsigned int)rango);
        int id = crear_archivo(d, tam_kb);

        if (id == -1) {
            double frag = calcular_fragmentacion_externa(d);
            printf("\n[t=%02ds][FIN] Espacio insuficiente o fragmentacion impide asignar archivo de %d KB (Libres: %d/%d bloques | Frag. externa: %.2f%%).\n",
                   tiempo, tam_kb, d->bloques_libres, d->total_bloques, frag);
            d->activa = false;
            pthread_mutex_unlock(&d->lock);
            break;
        }

        double frag = calcular_fragmentacion_externa(d);
        printf("[t=%02ds][CREAR] Archivo #%d (%d KB) asignado | Libres: %d/%d | Frag. externa: %.2f%%\n",
               tiempo, id, tam_kb, d->bloques_libres, d->total_bloques, frag);
        mostrar_asignacion_archivo(d, id);
        pthread_mutex_unlock(&d->lock);

        if (!esperar_segundos(d, 2)) break;
        tiempo += 2;
    }

    return NULL;
}

static void *hilo_eliminacion(void *arg) {
    Disco *d = (Disco *)arg;
    unsigned int seed = (unsigned int)time(NULL) ^ (unsigned int)(uintptr_t)pthread_self() ^ 2U;

    if (!esperar_segundos(d, 30)) return NULL;
    int tiempo = 30;

    while (simulacion_activa(d)) {
        pthread_mutex_lock(&d->lock);
        if (!d->activa) {
            pthread_mutex_unlock(&d->lock);
            break;
        }

        int id = seleccionar_archivo_aleatorio(d, &seed);
        if (id != -1 && eliminar_archivo(d, id)) {
            double frag = calcular_fragmentacion_externa(d);
            printf("[t=%02ds][ELIMINAR] Archivo #%d eliminado | Libres: %d/%d | Frag. externa: %.2f%%\n",
                   tiempo, id, d->bloques_libres, d->total_bloques, frag);
        }
        pthread_mutex_unlock(&d->lock);

        if (!esperar_segundos(d, 5)) break;
        tiempo += 5;
    }

    return NULL;
}

static void *hilo_acceso(void *arg) {
    Disco *d = (Disco *)arg;
    unsigned int seed = (unsigned int)time(NULL) ^ (unsigned int)(uintptr_t)pthread_self() ^ 3U;

    if (!esperar_segundos(d, 30)) return NULL;
    int tiempo = 30;

    while (simulacion_activa(d)) {
        pthread_mutex_lock(&d->lock);
        if (!d->activa) {
            pthread_mutex_unlock(&d->lock);
            break;
        }

        int id = seleccionar_archivo_aleatorio(d, &seed);
        if (id != -1) {
            int tam_kb = obtener_tamano_archivo(d, id);
            long long max_bytes = (long long)tam_kb * 1024;
            long long rnd = ((long long)rand_r(&seed) << 31) ^ (long long)rand_r(&seed);
            long long pos_logica = rnd % max_bytes;

            ResultadoAcceso acc = acceder_posicion(d, id, pos_logica);
            if (acc.ok) {
                double frag = calcular_fragmentacion_externa(d);
                printf("[t=%02ds][ACCESO] Archivo #%d (%d KB) | Pos. logica: %lld B (Bloque logico %d) -> Bloque fisico: %d | Accesos I/O: %d | Frag. externa: %.2f%%\n",
                       tiempo, acc.id_archivo, acc.tam_kb, acc.pos_bytes,
                       acc.bloque_logico, acc.bloque_fisico, acc.accesos_io, frag);
            }
        }
        pthread_mutex_unlock(&d->lock);

        if (!esperar_segundos(d, 5)) break;
        tiempo += 5;
    }

    return NULL;
}

int main(void) {
    int disco_mb, bloque_kb, min_kb, max_kb;
    Mecanismo mec;

    printf("=== Simulador de Gestion de Almacenamiento Secundario ===\n");

    if (!leer_entero("Ingrese tamano del disco (MB) [1 - 10240]: ", 1, 10240, &disco_mb)) return 1;
    int max_disco_kb = disco_mb * 1024;

    if (!leer_entero("Ingrese tamano de cada bloque (KB): ", 1, max_disco_kb, &bloque_kb)) return 1;
    if (!leer_mecanismo(&mec)) return 1;
    if (!leer_entero("Ingrese tamano minimo de archivo (KB): ", 1, max_disco_kb, &min_kb)) return 1;
    if (!leer_entero("Ingrese tamano maximo de archivo (KB): ", min_kb, max_disco_kb, &max_kb)) return 1;

    Disco disco;
    if (!inicializar_disco(&disco, disco_mb, bloque_kb, mec, min_kb, max_kb)) {
        fprintf(stderr, "Error al inicializar estructuras del disco.\n");
        return 1;
    }

    printf("\n[OK] Disco inicializado: %d MB divididos en %d bloques de %d KB.\n",
           disco.disco_mb, disco.total_bloques, disco.bloque_kb);
    printf("[INFO] Iniciando simulacion (creacion cada 2s; eliminacion y acceso cada 5s desde t=30s)...\n\n");

    pthread_t th_crear, th_eliminar, th_acceder;
    pthread_create(&th_crear, NULL, hilo_creacion, &disco);
    pthread_create(&th_eliminar, NULL, hilo_eliminacion, &disco);
    pthread_create(&th_acceder, NULL, hilo_acceso, &disco);

    pthread_join(th_crear, NULL);
    pthread_join(th_eliminar, NULL);
    pthread_join(th_acceder, NULL);

    mostrar_estadisticas_finales(&disco);
    liberar_disco(&disco);
    return 0;
}