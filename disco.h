#ifndef DISCO_H
#define DISCO_H

#include <pthread.h>
#include <stdbool.h>

#define TAM_PUNTERO 4

typedef enum {
    ASIG_CONTIGUA = 1,
    ASIG_ENLAZADA = 2,
    ASIG_INDEXADA = 3
} Mecanismo;

typedef struct {
    int id;
    bool ocupado;
    bool es_indice;
    int id_archivo;
    int siguiente;
} Bloque;

typedef struct {
    int id;
    int tam_kb;
    int bloques_datos;
    int bloques_totales;
    int start;
    int end;
    int index_block;
    int *tabla_indice;
    bool activo;
} Archivo;

typedef struct {
    bool ok;
    int id_archivo;
    int tam_kb;
    long long pos_bytes;
    int bloque_logico;
    int bloque_fisico;
    int accesos_io;
} ResultadoAcceso;

typedef struct {
    int disco_mb;
    int bloque_kb;
    int total_bloques;
    int bloques_libres;
    Mecanismo mecanismo;
    int min_archivo_kb;
    int max_archivo_kb;

    Bloque *bloques;
    Archivo *archivos;
    int num_archivos;
    int cap_archivos;
    int next_id;

    int creados;
    int eliminados;
    int activos;

    long long total_busquedas;
    long long total_accesos_io;

    bool activa;
    pthread_mutex_t lock;
} Disco;

bool inicializar_disco(Disco *d, int disco_mb, int bloque_kb, Mecanismo mec, int min_kb, int max_kb);
void liberar_disco(Disco *d);
int crear_archivo(Disco *d, int tam_kb);
bool eliminar_archivo(Disco *d, int id_archivo);
int seleccionar_archivo_aleatorio(const Disco *d, unsigned int *seed);
int obtener_tamano_archivo(const Disco *d, int id_archivo);
ResultadoAcceso acceder_posicion(Disco *d, int id_archivo, long long pos_bytes);
double calcular_fragmentacion_externa(const Disco *d);
void mostrar_asignacion_archivo(const Disco *d, int id_archivo);
void mostrar_estadisticas_finales(const Disco *d);

#endif