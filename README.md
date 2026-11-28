# Simulador de Asignacion de Espacio en Disco

Simulador en **C17** con soporte `pthread` para analizar el comportamiento de tres mecanismos clasicos de asignacion de bloques en disco: **contigua**, **enlazada** e **indexada**. Evalua ocupacion de bloques, fragmentacion externa, costos de acceso a disco y condiciones de detencion anticipada.

Repositorio: [https://github.com/AlondraAgurto/Tarea-3-sistemas-operativos](https://github.com/AlondraAgurto/Tarea-3-sistemas-operativos)

---

## Caracteristicas principales

* **Mecanismos de asignacion**
  * **Contigua (`contigua`):** reserva un tramo continuo de bloques libres y permite acceso directo en `1` acceso por bloque logico.
  * **Enlazada (`enlazada`):** asigna bloques libres enlazados mediante puntero al siguiente bloque; acceder a la posicion logica `k` requiere recorrer los enlaces (`k + 1` accesos).
  * **Indexada (`indexada`):** reserva un bloque indice con las direcciones de los bloques de datos, realizando `2` accesos (bloque indice + bloque de datos).
* **Dinamica de simulacion**
  * Creacion periodica de archivos cada `2s` dentro del rango `[tam_min_archivo_kb, tam_max_archivo_kb]`.
  * Eliminacion y acceso periodicos desde `t = 30s` cada `5s`.
  * Corte anticipado si no es posible asignar un archivo por falta de espacio o por fragmentacion externa en asignacion contigua.
* **Resumen de estadisticas**
  * Tamano del disco, tamano de bloque y bloques totales, ocupados y libres al cierre.
  * Fragmentacion externa en bloques, creaciones exitosas, eliminaciones, eventos de acceso, accesos totales a disco, promedio de accesos por bloque, fallos de asignacion y si hubo corte por fragmentacion.

---

## Estructura del proyecto

* `main.c`: entrada del programa, validacion de parametros, creacion del disco, ejecucion de la simulacion y reporte final.
* `parametros.h` / `parametros.c`: lectura y validacion de los parametros ingresados por consola.
* `estructuras.h` / `estructuras.c`: definiciones de estructuras (`Disco`, `Archivo`, etc.).
* `disco.h` / `disco.c`: creacion y liberacion del disco, gestion de bloques y metricas de espacio/fragmentacion.
* `contigua.h` / `contigua.c`: logica de asignacion y acceso contiguo.
* `enlazada.h` / `enlazada.c`: logica de asignacion y acceso enlazado.
* `indexada.h` / `indexada.c`: logica de asignacion y acceso indexado.
* `simulacion.h` / `simulacion.c`: ciclo temporal, eventos periodicos, sincronizacion (`pthread_mutex_t`) y condiciones de corte.
* `estadisticas.h` / `estadisticas.c`: calculo e impresion del resumen final.
* `Makefile`: compilacion modular con `gcc -std=c17 -Wall -Wextra -pthread`.

---

## Compilacion y ejecucion

Compilar desde cero:

make clean && make

Ejecutar en modo interactivo:

./simulador_disco

El programa pedira en orden:
1. Tamano del disco (MB).
2. Tamano de bloque (KB).
3. Mecanismo de asignacion (`contigua`, `enlazada` o `indexada`).
4. Tamano minimo de archivo (KB).
5. Tamano maximo de archivo (KB).

Ejemplo de ejecucion directa por tuberia:

printf "2\n4\nenlazada\n4\n8\n" | ./simulador_disco

---

## Asignatura

* **Curso:** Sistemas Operativos
* **Repositorio:** [AlondraAgurto/Tarea-3-sistemas-operativos](https://github.com/AlondraAgurto/Tarea-3-sistemas-operativos)