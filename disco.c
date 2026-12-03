#define _POSIX_C_SOURCE 200809L
#include "disco.h"
#include <stdlib.h>
#include <stdio.h>

bool inicializar_disco(Disco *d, int disco_mb, int bloque_kb, Mecanismo mec, int min_kb, int max_kb) {
    d->disco_mb = disco_mb;
    d->bloque_kb = bloque_kb;
    d->total_bloques = (disco_mb * 1024) / bloque_kb;
    d->bloques_libres = d->total_bloques;
    d->mecanismo = mec;
    d->min_archivo_kb = min_kb;
    d->max_archivo_kb = max_kb;

    d->bloques = malloc(sizeof(Bloque) * (size_t)d->total_bloques);
    if (!d->bloques) return false;

    for (int i = 0; i < d->total_bloques; i++) {
        d->bloques[i].id = i;
        d->bloques[i].ocupado = false;
        d->bloques[i].es_indice = false;
        d->bloques[i].id_archivo = -1;
        d->bloques[i].siguiente = -1;
    }

    d->cap_archivos = 64;
    d->num_archivos = 0;
    d->next_id = 1;
    d->archivos = malloc(sizeof(Archivo) * (size_t)d->cap_archivos);
    if (!d->archivos) {
        free(d->bloques);
        return false;
    }

    d->creados = 0;
    d->eliminados = 0;
    d->activos = 0;
    d->total_busquedas = 0;
    d->total_accesos_io = 0;

    pthread_mutex_init(&d->lock, NULL);
    d->activa = true;
    return true;
}

void liberar_disco(Disco *d) {
    pthread_mutex_destroy(&d->lock);
    for (int i = 0; i < d->num_archivos; i++) {
        free(d->archivos[i].tabla_indice);
    }
    free(d->archivos);
    free(d->bloques);
}

static bool asignar_contigua(Disco *d, Archivo *arch) {
    int necesarios = (arch->tam_kb + d->bloque_kb - 1) / d->bloque_kb;
    if (d->bloques_libres < necesarios) return false;

    int consecutivos = 0;
    int inicio = -1;

    for (int i = 0; i < d->total_bloques; i++) {
        if (!d->bloques[i].ocupado) {
            if (consecutivos == 0) inicio = i;
            consecutivos++;
            if (consecutivos == necesarios) {
                for (int j = inicio; j < inicio + necesarios; j++) {
                    d->bloques[j].ocupado = true;
                    d->bloques[j].es_indice = false;
                    d->bloques[j].id_archivo = arch->id;
                    d->bloques[j].siguiente = -1;
                }
                arch->bloques_datos = necesarios;
                arch->bloques_totales = necesarios;
                arch->start = inicio;
                arch->end = inicio + necesarios - 1;
                arch->index_block = -1;
                arch->tabla_indice = NULL;
                return true;
            }
        } else {
            consecutivos = 0;
            inicio = -1;
        }
    }
    return false;
}

static bool asignar_enlazada(Disco *d, Archivo *arch) {
    long long bytes_archivo = (long long)arch->tam_kb * 1024;
    int bytes_utiles = (d->bloque_kb * 1024) - TAM_PUNTERO;
    if (bytes_utiles <= 0) return false;

    int necesarios = (int)((bytes_archivo + bytes_utiles - 1) / bytes_utiles);
    if (d->bloques_libres < necesarios) return false;

    int asignados = 0;
    int anterior = -1;
    int primero = -1;

    for (int i = 0; i < d->total_bloques && asignados < necesarios; i++) {
        if (!d->bloques[i].ocupado) {
            d->bloques[i].ocupado = true;
            d->bloques[i].es_indice = false;
            d->bloques[i].id_archivo = arch->id;
            d->bloques[i].siguiente = -1;

            if (primero == -1) primero = i;
            if (anterior != -1) d->bloques[anterior].siguiente = i;
            anterior = i;
            asignados++;
        }
    }

    arch->bloques_datos = necesarios;
    arch->bloques_totales = necesarios;
    arch->start = primero;
    arch->end = anterior;
    arch->index_block = -1;
    arch->tabla_indice = NULL;
    return true;
}

static bool asignar_indexada(Disco *d, Archivo *arch) {
    int datos = (arch->tam_kb + d->bloque_kb - 1) / d->bloque_kb;
    int max_punteros = (d->bloque_kb * 1024) / TAM_PUNTERO;
    if (datos > max_punteros) return false;

    int totales = datos + 1;
    if (d->bloques_libres < totales) return false;

    int *tabla = malloc(sizeof(int) * (size_t)datos);
    if (!tabla) return false;

    int idx_block = -1;
    int asignados = 0;

    for (int i = 0; i < d->total_bloques && (idx_block == -1 || asignados < datos); i++) {
        if (!d->bloques[i].ocupado) {
            d->bloques[i].ocupado = true;
            d->bloques[i].id_archivo = arch->id;
            d->bloques[i].siguiente = -1;

            if (idx_block == -1) {
                idx_block = i;
                d->bloques[i].es_indice = true;
            } else {
                d->bloques[i].es_indice = false;
                tabla[asignados++] = i;
            }
        }
    }

    arch->bloques_datos = datos;
    arch->bloques_totales = totales;
    arch->start = tabla[0];
    arch->end = tabla[datos - 1];
    arch->index_block = idx_block;
    arch->tabla_indice = tabla;
    return true;
}

int crear_archivo(Disco *d, int tam_kb) {
    if (d->num_archivos == d->cap_archivos) {
        int nueva_cap = d->cap_archivos * 2;
        Archivo *tmp = realloc(d->archivos, sizeof(Archivo) * (size_t)nueva_cap);
        if (!tmp) return -1;
        d->archivos = tmp;
        d->cap_archivos = nueva_cap;
    }

    Archivo nuevo;
    nuevo.id = d->next_id;
    nuevo.tam_kb = tam_kb;
    nuevo.bloques_datos = 0;
    nuevo.bloques_totales = 0;
    nuevo.start = -1;
    nuevo.end = -1;
    nuevo.index_block = -1;
    nuevo.tabla_indice = NULL;
    nuevo.activo = true;

    bool ok = false;
    if (d->mecanismo == ASIG_CONTIGUA) ok = asignar_contigua(d, &nuevo);
    else if (d->mecanismo == ASIG_ENLAZADA) ok = asignar_enlazada(d, &nuevo);
    else if (d->mecanismo == ASIG_INDEXADA) ok = asignar_indexada(d, &nuevo);

    if (!ok) return -1;

    d->archivos[d->num_archivos++] = nuevo;
    d->next_id++;
    d->bloques_libres -= nuevo.bloques_totales;
    d->creados++;
    d->activos++;

    return nuevo.id;
}

bool eliminar_archivo(Disco *d, int id_archivo) {
    Archivo *arch = NULL;
    for (int i = 0; i < d->num_archivos; i++) {
        if (d->archivos[i].activo && d->archivos[i].id == id_archivo) {
            arch = &d->archivos[i];
            break;
        }
    }
    if (!arch) return false;

    if (d->mecanismo == ASIG_CONTIGUA) {
        for (int i = arch->start; i <= arch->end; i++) {
            d->bloques[i].ocupado = false;
            d->bloques[i].id_archivo = -1;
            d->bloques[i].siguiente = -1;
        }
    } else if (d->mecanismo == ASIG_ENLAZADA) {
        int actual = arch->start;
        while (actual != -1) {
            int sig = d->bloques[actual].siguiente;
            d->bloques[actual].ocupado = false;
            d->bloques[actual].id_archivo = -1;
            d->bloques[actual].siguiente = -1;
            actual = sig;
        }
    } else if (d->mecanismo == ASIG_INDEXADA) {
        for (int i = 0; i < arch->bloques_datos; i++) {
            int b = arch->tabla_indice[i];
            d->bloques[b].ocupado = false;
            d->bloques[b].id_archivo = -1;
        }
        d->bloques[arch->index_block].ocupado = false;
        d->bloques[arch->index_block].es_indice = false;
        d->bloques[arch->index_block].id_archivo = -1;
        free(arch->tabla_indice);
        arch->tabla_indice = NULL;
    }

    d->bloques_libres += arch->bloques_totales;
    d->activos--;
    d->eliminados++;
    arch->activo = false;
    return true;
}

int seleccionar_archivo_aleatorio(const Disco *d, unsigned int *seed) {
    if (d->activos <= 0) return -1;

    int objetivo = (int)(rand_r(seed) % (unsigned int)d->activos);
    int contador = 0;
    for (int i = 0; i < d->num_archivos; i++) {
        if (d->archivos[i].activo) {
            if (contador == objetivo) return d->archivos[i].id;
            contador++;
        }
    }
    return -1;
}

int obtener_tamano_archivo(const Disco *d, int id_archivo) {
    for (int i = 0; i < d->num_archivos; i++) {
        if (d->archivos[i].activo && d->archivos[i].id == id_archivo) {
            return d->archivos[i].tam_kb;
        }
    }
    return -1;
}

ResultadoAcceso acceder_posicion(Disco *d, int id_archivo, long long pos_bytes) {
    ResultadoAcceso res = {false, id_archivo, 0, pos_bytes, -1, -1, 0};

    const Archivo *arch = NULL;
    for (int i = 0; i < d->num_archivos; i++) {
        if (d->archivos[i].activo && d->archivos[i].id == id_archivo) {
            arch = &d->archivos[i];
            break;
        }
    }
    if (!arch) return res;

    long long tam_bytes = (long long)arch->tam_kb * 1024;
    if (pos_bytes < 0 || pos_bytes >= tam_bytes) return res;

    res.tam_kb = arch->tam_kb;

    if (d->mecanismo == ASIG_CONTIGUA) {
        long long bytes_bloque = (long long)d->bloque_kb * 1024;
        int b_logico = (int)(pos_bytes / bytes_bloque);
        res.bloque_logico = b_logico;
        res.bloque_fisico = arch->start + b_logico;
        res.accesos_io = 1;
        res.ok = true;
    } else if (d->mecanismo == ASIG_ENLAZADA) {
        long long bytes_utiles = ((long long)d->bloque_kb * 1024) - TAM_PUNTERO;
        int b_logico = (int)(pos_bytes / bytes_utiles);
        int actual = arch->start;
        int accesos = 1;

        for (int paso = 0; paso < b_logico && actual != -1; paso++) {
            actual = d->bloques[actual].siguiente;
            accesos++;
        }

        if (actual != -1) {
            res.bloque_logico = b_logico;
            res.bloque_fisico = actual;
            res.accesos_io = accesos;
            res.ok = true;
        }
    } else if (d->mecanismo == ASIG_INDEXADA) {
        long long bytes_bloque = (long long)d->bloque_kb * 1024;
        int b_logico = (int)(pos_bytes / bytes_bloque);
        if (b_logico < arch->bloques_datos) {
            res.bloque_logico = b_logico;
            res.bloque_fisico = arch->tabla_indice[b_logico];
            res.accesos_io = 2;
            res.ok = true;
        }
    }

    if (res.ok) {
        d->total_busquedas++;
        d->total_accesos_io += res.accesos_io;
    }

    return res;
}

double calcular_fragmentacion_externa(const Disco *d) {
    if (d->mecanismo != ASIG_CONTIGUA || d->bloques_libres == 0) return 0.0;

    int max_hueco = 0;
    int hueco_actual = 0;

    for (int i = 0; i < d->total_bloques; i++) {
        if (!d->bloques[i].ocupado) {
            hueco_actual++;
            if (hueco_actual > max_hueco) max_hueco = hueco_actual;
        } else {
            hueco_actual = 0;
        }
    }

    return (1.0 - ((double)max_hueco / (double)d->bloques_libres)) * 100.0;
}

void mostrar_asignacion_archivo(const Disco *d, int id_archivo) {
    for (int i = 0; i < d->num_archivos; i++) {
        if (d->archivos[i].activo && d->archivos[i].id == id_archivo) {
            const Archivo *a = &d->archivos[i];
            printf("  -> Archivo #%d (%d KB) | Bloques totales: %d | ",
                   a->id, a->tam_kb, a->bloques_totales);
            if (d->mecanismo == ASIG_CONTIGUA) {
                printf("Bloques fisicos: [%d..%d]\n", a->start, a->end);
            } else if (d->mecanismo == ASIG_ENLAZADA) {
                printf("Cadena: ");
                int curr = a->start;
                while (curr != -1) {
                    printf("%d%s", curr, d->bloques[curr].siguiente != -1 ? " -> " : "\n");
                    curr = d->bloques[curr].siguiente;
                }
            } else {
                printf("Index block: [%d] -> Datos: [", a->index_block);
                for (int j = 0; j < a->bloques_datos; j++) {
                    printf("%d%s", a->tabla_indice[j], j < a->bloques_datos - 1 ? ", " : "]\n");
                }
            }
            return;
        }
    }
}

void mostrar_estadisticas_finales(const Disco *d) {
    int ocupados = d->total_bloques - d->bloques_libres;
    double utilizacion = ((double)ocupados / (double)d->total_bloques) * 100.0;
    double frag = calcular_fragmentacion_externa(d);
    double prom_io = (d->total_busquedas > 0)
        ? ((double)d->total_accesos_io / (double)d->total_busquedas)
        : 0.0;

    const char *mec_str = (d->mecanismo == ASIG_CONTIGUA) ? "Contigua" :
                          (d->mecanismo == ASIG_ENLAZADA) ? "Enlazada" : "Indexada";

    printf("\n======================================================\n");
    printf("          ESTADISTICAS FINALES DE SIMULACION          \n");
    printf("======================================================\n");
    printf("Mecanismo de asignacion : %s\n", mec_str);
    printf("Utilizacion del disco   : %.2f%% (%d / %d bloques ocupados)\n",
           utilizacion, ocupados, d->total_bloques);
    printf("Archivos creados        : %d\n", d->creados);
    printf("Archivos eliminados     : %d\n", d->eliminados);
    printf("Archivos activos        : %d\n", d->activos);
    printf("Fragmentacion externa   : %.2f%%\n", frag);
    printf("Accesos simulados       : %lld\n", d->total_busquedas);
    printf("Promedio accesos I/O    : %.2f accesos/busqueda\n", prom_io);
    printf("======================================================\n");
}