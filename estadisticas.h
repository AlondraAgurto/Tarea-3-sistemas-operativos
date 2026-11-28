#ifndef ESTADISTICAS_H
#define ESTADISTICAS_H

#include <stdbool.h>
#include "disco.h"
#include "parametros.h"
#include "simulacion.h"

typedef struct {
    int bloques_totales;
    int bloques_ocupados;
    int bloques_libres;
    int bloques_fragmentacion_externa; // Total de bloques libres fragmentados (no solo cantidad de huecos)
    int eventos_creacion;
    int eventos_eliminacion;
    int eventos_acceso;
    int fallos_asignacion;
    int total_accesos_disco;
    bool detenida_por_fragmentacion;
} EstadisticasSimulacion;

void calcular_estadisticas(const Disco *disco, const EstadoSimulacion *estado, EstadisticasSimulacion *stats);
void imprimir_estadisticas(const ParametrosSimulacion *params, const EstadisticasSimulacion *stats);

#endif