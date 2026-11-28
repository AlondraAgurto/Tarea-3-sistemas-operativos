#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "estructuras.h"
#include "disco.h"
#include "parametros.h"
#include "simulacion.h"
#include "estadisticas.h"

#define TIEMPO_MAXIMO_SIMULACION 60

// Función principal del programa de simulación de un sistema de archivos.
int main(void) {
    srand((unsigned int)time(NULL)); // Inicializa la semilla para la generación de números aleatorios

    // Leer y validar los parámetros de simulación desde la entrada estándar
    ParametrosSimulacion params;
    if (!leer_y_validar_parametros(&params)) {
        fprintf(stderr, "Error al leer o validar los parametros de simulacion.\n");
        return 1;
    }

    // Crear el disco con los parámetros especificados
    Disco *disco = crear_disco(params.total_bloques, params.tamano_bloque_kb);
    if (!disco) {
        fprintf(stderr, "Error al crear el disco.\n");
        return 1;
    }

    // Imprimir información inicial sobre el disco creado
    printf("Disco creado con exito (%d bloques libres de %d KB).\n",
           calcular_espacio_libre(disco), params.tamano_bloque_kb);
    // Inicializar el estado de la simulación
    EstadoSimulacion estado;
    inicializar_simulacion(&estado, TIEMPO_MAXIMO_SIMULACION);
    
    // Ejecutar la simulación con el disco, parámetros y estado inicializados
    if (!ejecutar_simulacion(disco, &params, &estado)) {
        fprintf(stderr, "Error durante la ejecucion de la simulacion.\n");
        destruir_simulacion(&estado);
        liberar_disco(disco);
        return 1;
    }

    // Calcular y mostrar las estadísticas finales de la simulación
    EstadisticasSimulacion stats;
    calcular_estadisticas(disco, &estado, &stats);
    imprimir_estadisticas(&params, &stats);

    // Limpiar recursos y finalizar la simulación
    destruir_simulacion(&estado);
    liberar_disco(disco);

    return 0;
}