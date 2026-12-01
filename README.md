# Simulador de Asignacion de Espacio en Disco

Simulador en **C17** con soporte `pthread` para analizar el comportamiento de tres mecanismos clasicos de asignacion de bloques en disco: **contigua**, **enlazada** e **indexada**. Evalua ocupacion de bloques, fragmentacion externa, costos de acceso a disco y condiciones de detencion anticipada.

Repositorio: [https://github.com/AlondraAgurto/Tarea-3-sistemas-operativos](https://github.com/AlondraAgurto/Tarea-3-sistemas-operativos)

---

## Compilacion y ejecucion

El proyecto esta desarrollado y probado en entorno UNIX/Linux y compila de forma estricta con el `Makefile`:

make clean && make

La regla `all` compila con `gcc -std=c17 -Wall -Wextra -g` y enlaza `-pthread`, generando el binario `./simulador_disco`.

Para ejecutar el simulador:

./simulador_disco

Ejemplo de ejecucion no interactiva por entrada estandar:

printf "2\n4\nenlazada\n4\n8\n" | ./simulador_disco

---

## Parametros de entrada

Al iniciar, el programa solicita y valida los siguientes parametros por consola:

1. **Tamano del disco (MB):** entero positivo; se convierte a kilobytes (`MB * 1024`) y se divide en `total_bloques = (tamano_disco_mb * 1024) / tamano_bloque_kb`.
2. **Tamano de bloque (KB):** entero positivo; debe permitir al menos un bloque en el disco (`total_bloques > 0`).
3. **Mecanismo de asignacion:** `contigua`, `enlazada` o `indexada` (se normaliza a minusculas y limpia espacios al leer).
4. **Tamano minimo de archivo (KB):** entero positivo.
5. **Tamano maximo de archivo (KB):** entero positivo, mayor o igual al tamano minimo y menor o igual a la capacidad total del disco en KB (`total_bloques * tamano_bloque_kb`).

---

## Funciones implementadas

- **Parametros (`parametros.h` / `parametros.c`):**
  - `leer_y_validar_parametros`: coordina la lectura y validacion de tamano de disco, tamano de bloque, mecanismo y rango de tamanos de archivo en `ParametrosSimulacion`.
  - `nombre_mecanismo`: retorna el nombre legible (`"contigua"`, `"enlazada"`, `"indexada"` o `"desconocido"`).
- **Estructuras y disco (`estructuras.h` / `estructuras.c` / `disco.h` / `disco.c`):**
  - `crear_disco` y `liberar_disco`: reservan y liberan la estructura `Disco`, su arreglo de `Bloque` y los arreglos de indices asociados.
  - `crear_archivo` y `liberar_archivo`: crean y liberan estructuras `Archivo` y sus arreglos `bloques_datos`.
  - `reservar_bloque` y `liberar_bloque`: marcan bloques como ocupados o libres, registran el nombre de archivo y limpian punteros `siguiente` o arreglos `indices`.
  - `calcular_bloques`: calcula la cantidad de bloques necesarios con division techo `(tamano_kb + tamano_bloque_kb - 1) / tamano_bloque_kb`.
  - `calcular_espacio_libre` y `calcular_fragmentacion_externa`: contabilizan bloques libres y huecos de bloques libres en el disco.
- **Mecanismos de asignacion (`contigua.*`, `enlazada.*`, `indexada.*`):**
  - `asignar_contigua` y `acceder_contigua`: asignan un tramo contiguo de bloques libres y acceden en un acceso directo (`1` acceso) segun el indice de bloque logico.
  - `asignar_enlazada` y `acceder_enlazada`: asignan bloques libres enlazandolos mediante el campo `siguiente` (terminando en `-1`) y recorren la cadena paso a paso para localizar la posicion logica solicitada.
  - `asignar_indexada` y `acceder_indexada`: reservan un bloque indice con las direcciones de los bloques de datos y resuelven el acceso consultando el bloque indice y el bloque de datos (`2` accesos).
- **Simulacion y estadisticas (`simulacion.h` / `simulacion.c` / `estadisticas.h` / `estadisticas.c` / `main.c`):**
  - `inicializar_simulacion`, `destruir_simulacion` y `ejecutar_simulacion`: ejecutan el ciclo de simulacion hasta `tiempo_maximo` (`60s`), creando archivos cada `2s` y ejecutando eliminaciones y accesos periodicos cada `5s` a partir de `t = 30s`, protegiendo el estado con `pthread_mutex_t` y liberando archivos activos remanentes al cerrar.
  - `calcular_estadisticas` e `imprimir_estadisticas`: calculan ocupacion final, fragmentacion externa en bloques, eventos realizados, accesos totales a disco, promedio de accesos por evento, fallos de asignacion y si hubo corte por fragmentacion, mostrando el resumen ordenado por consola.

---

## Decisiones de diseno

- **Representacion logica del disco por arreglo de bloques:** cada `Bloque` almacena estado `ocupado`, `nombre_archivo`, enlace `siguiente` para asignacion enlazada y arreglo `indices` (`num_indices`) para asignacion indexada, manteniendo un seguimiento directo de la ocupacion sin crear archivos reales en el sistema operativo.
- **Sincronizacion con `pthread_mutex_t`:** `EstadoSimulacion` incluye un `pthread_mutex_t` inicializado y destruido en el ciclo de vida de la simulacion para proteger el acceso seguro a contadores y banderas de estado durante la ejecucion y el calculo de estadisticas.
- **Corte anticipado por espacio o fragmentacion externa:** cuando falla la asignacion de un archivo nuevo, se registra el fallo y se detiene la simulacion; en `contigua`, si el total de bloques libres alcanza para el archivo pero no existe un tramo contiguo suficiente, se marca `detenida_por_fragmentacion = true` y se informa el motivo antes de imprimir las estadisticas finales.
- **Medicion de fragmentacion externa en bloques:** en `estadisticas.c`, la fragmentacion externa al cierre se cuantifica como `total_libres - max_tramo_libre` (los bloques libres que quedan aislados fuera del mayor tramo contiguo disponible), mientras que `disco.c` tambien expone `calcular_fragmentacion_externa` para el conteo de huecos libres.

---

## Asignatura

- **Curso:** Sistemas Operativos
- **Repositorio:** [https://github.com/AlondraAgurto/Tarea-3-sistemas-operativos](https://github.com/AlondraAgurto/Tarea-3-sistemas-operativos)