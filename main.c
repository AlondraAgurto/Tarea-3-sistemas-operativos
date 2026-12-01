#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "estructuras.h"
#include "disco.h"
#include "parametros.h"
#include "simulacion.h"
#include "estadisticas.h"

#define TIEMPO_MAXIMO_SIMULACION 60 // Duración máxima en segundos de la simulación

int main(void) {
    srand((unsigned int)time(NULL)); // Inicializa la semilla aleatoria para los eventos y tamaños de archivos

    ParametrosSimulacion params; // Estructura que almacenará los parámetros configurados por el usuario
    if (!leer_y_validar_parametros(&params)) { // Lee y valida los parámetros iniciales de entrada
        fprintf(stderr, "Error al leer o validar los parametros de simulacion.\n"); // Informa el error por salida estándar de errores
        return 1; // Finaliza con código de error
    }

    Disco *disco = crear_disco(params.total_bloques, params.tamano_bloque_kb); // Crea el disco lógico según los parámetros validados
    if (!disco) { // Verifica que el disco se haya creado correctamente
        fprintf(stderr, "Error al crear el disco.\n"); // Informa el fallo de reserva de memoria para el disco
        return 1; // Finaliza con código de error
    }

    printf("\n⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘\n"); // Separador inicial en consola
    printf("   Disco creado: %d bloques libres (%d KB por bloque)\n", // Muestra la capacidad inicial del disco
           calcular_espacio_libre(disco), params.tamano_bloque_kb); // Calcula bloques libres iniciales y tamaño de bloque
    printf("⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘⫘\\n\n"); // Cierre del encabezado inicial

    EstadoSimulacion estado; // Estructura compartida para el estado y métricas concurrentes de la simulación
    inicializar_simulacion(&estado, TIEMPO_MAXIMO_SIMULACION); // Inicializa el estado, mutex y tiempo límite de ejecución

    if (!ejecutar_simulacion(disco, &params, &estado)) { // Ejecuta el bucle/hilos principales de asignación, acceso y liberación
        fprintf(stderr, "Error durante la ejecucion de la simulacion.\n"); // Reporta si ocurrió un fallo durante la simulación
        destruir_simulacion(&estado); // Libera recursos asociados al estado de simulación
        liberar_disco(disco); // Libera toda la memoria reservada para el disco
        return 1; // Finaliza con código de error
    }

    EstadisticasSimulacion stats; // Estructura para consolidar los resultados finales de la simulación
    calcular_estadisticas(disco, &estado, &stats); // Calcula métricas de disco, fragmentación y costos de acceso
    imprimir_estadisticas(&params, &stats); // Imprime en consola el resumen final ordenado

    destruir_simulacion(&estado); // Limpia los recursos de sincronización y estado de la simulación
    liberar_disco(disco); // Libera la memoria del disco antes de salir

    return 0; // Terminación exitosa del programa
}