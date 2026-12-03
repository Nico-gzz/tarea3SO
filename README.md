# Tarea 3 — Simulador de Gestión de Almacenamiento Secundario

**Asignatura:** Sistemas Operativos  
**Profesor:** Yerko Ortiz  
**Estudiante:** Nicolás Esteban González Fontecilla  
**Lenguaje:** C17 (`gcc -Wall -Wextra -std=c17 -lpthread`)  

---

## Video Demostrativo

- **Enlace a YouTube:** [Ver demostración completa del simulador en ejecución](https://youtu.be/-weoW_I9AmY)

---

## Descripción del Proyecto

Este proyecto implementa un simulador concurrente en C que modela la administración de bloques de almacenamiento secundario bajo tres estrategias clásicas de asignación de archivos:

1. **Asignación Contigua (*First-Fit*):** Asigna un rango de bloques libres adyacentes (`[inicio .. inicio + n - 1]`). Permite acceso directo en **$1$ operación de I/O** (`inicio + desplazamiento`), pero produce **fragmentación externa** tras eliminaciones intermedias.
2. **Asignación Enlazada:** Utiliza bloques dispersos en cualquier posición libre del disco. Descuenta **$4\text{ bytes}$** (`TAM_PUNTERO`) por bloque para almacenar el puntero al siguiente nodo de la cadena. Elimina la fragmentación externa ($0.00\%$), pero el acceso secuencial a un bloque lógico $N$ requiere **$N + 1$ operaciones de I/O**.
3. **Asignación Indexada:** Reserva **1 bloque índice exclusivo** por archivo donde se almacenan los índices de todos sus bloques de datos dispersos. Mantiene la fragmentación externa en $0.00\%$ y garantiza acceso aleatorio en un costo constante de **$2$ operaciones de I/O** (lectura del bloque índice + lectura del bloque de datos).

---

## Arquitectura Modular

| Archivo | Responsabilidad |
| :--- | :--- |
| `disco.h` | Define constantes del sistema (`TAM_PUNTERO = 4B`), enumeraciones de modos de asignación y las estructuras `Bloque`, `Archivo` (FCB) y `Disco`, además de los prototipos de la interfaz. |
| `disco.c` | Implementa la inicialización y liberación de memoria dinámica, los algoritmos de asignación (`asignar_contigua`, `asignar_enlazada`, `asignar_indexada`), eliminación de archivos, cálculo de costos I/O y métricas de fragmentación. |
| `main.c` | Gestiona la interacción con el usuario y la simulación multihilo mediante **POSIX Threads (`pthread`)**, sincronizando el acceso al disco con `pthread_mutex_t` y realizando esperas fraccionadas con `nanosleep` ($100\text{ ms}$) para un cierre limpio e inmediato. |
| `Makefile` | Automatiza la compilación estricta desde cero y la limpieza de binarios y archivos objeto. |

---

## Modelo de Concurrencia

La simulación ejecuta tres hilos periódicos sincronizados sobre la instancia compartida de `Disco`:

- **Hilo de Creación:** Cada **$2\text{ segundos}$** genera un archivo de tamaño aleatorio dentro del rango configurado por el usuario e intenta asignarlo según el mecanismo activo. Si no hay espacio suficiente (o no existe un segmento contiguo adecuado), marca el disco como lleno y detiene la simulación.
- **Hilo de Eliminación:** A partir de **$t = 30\text{ segundos}$**, selecciona y elimina un archivo activo al azar cada **$5\text{ segundos}$**, liberando sus bloques y generando huecos libres.
- **Hilo de Acceso:** A partir de **$t = 30\text{ segundos}$**, realiza lecturas aleatorias sobre bloques lógicos de archivos activos cada **$5\text{ segundos}$**, contabilizando las operaciones de I/O reales según el método de asignación.

---

## Compilación y Ejecución

### Requisitos
- Compilador `gcc` con soporte para estándar **C17**
- Biblioteca `pthread` y utilidad `make` (entorno Linux / POSIX)

### Instrucciones

```bash
# Limpiar compilaciones anteriores y compilar desde cero
make clean && make

# Ejecutar el simulador
./simulador
```

Durante la ejecución interactiva se solicitan los siguientes parámetros:
1. **Tamaño total del disco** (en MB o KB, según configuración).
2. **Tamaño de cada bloque** (en KB).
3. **Mecanismo de asignación:** `1` (Contigua), `2` (Enlazada) o `3` (Indexada).
4. **Rango de tamaño de archivos a generar** (tamaño mínimo y máximo en KB).

---

## Métricas Reportadas al Finalizar

Al completarse la simulación, el programa despliega un resumen estadístico con:
- Total de archivos creados, eliminados y activos al cierre.
- Porcentaje de ocupación del disco y bloques libres restantes.
- **Fragmentación externa (%)** calculada sobre los bloques libres no aprovechables en asignación contigua ($0.00\%$ en enlazada e indexada).
- **Fragmentación interna promedio** generada en el último bloque de cada archivo.
- Total de accesos a archivos y **promedio de operaciones de I/O por acceso**.
