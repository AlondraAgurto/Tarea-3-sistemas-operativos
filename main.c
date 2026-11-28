#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "estructuras.h"
#include "disco.h"
#include "parametros.h"
#include "simulacion.h"
#include "estadisticas.h"

#define TIEMPO_MAXIMO_SIMULACION 60

int main(void) {
    srand((unsigned int)time(NULL));

    ParametrosSimulacion params;
    if (!leer_y_validar_parametros(&params)) {
        fprintf(stderr, "Error al leer o validar los parametros de simulacion.\n");
        return 1;
    }

    Disco *disco = crear_disco(params.total_bloques, params.tamano_bloque_kb);
    if (!disco) {
        fprintf(stderr, "Error al crear el disco.\n");
        return 1;
    }

    printf("Disco creado con exito (%d bloques libres de %d KB).\n",
           calcular_espacio_libre(disco), params.tamano_bloque_kb);

    EstadoSimulacion estado;
    inicializar_simulacion(&estado, TIEMPO_MAXIMO_SIMULACION);

    if (!ejecutar_simulacion(disco, &params, &estado)) {
        fprintf(stderr, "Error durante la ejecucion de la simulacion.\n");
        destruir_simulacion(&estado);
        liberar_disco(disco);
        return 1;
    }

    EstadisticasSimulacion stats;
    calcular_estadisticas(disco, &estado, &stats);
    imprimir_estadisticas(&params, &stats);

    destruir_simulacion(&estado);
    liberar_disco(disco);

    return 0;
}