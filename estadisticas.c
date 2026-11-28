#include <stdio.h>
#include <pthread.h>
#include "estadisticas.h"

// Función para calcular la fragmentación externa en bloques
static int calcular_fragmentacion_externa_bloques(const Disco *disco) {
    if (!disco || !disco->bloques || disco->total_bloques <= 0) {
        return 0;
    }

    int tramo_actual = 0;
    int max_tramo_libre = 0;
    int total_libres = 0;

    for (int i = 0; i < disco->total_bloques; i++) {
        if (!disco->bloques[i].ocupado) {
            total_libres++;
            tramo_actual++;
            if (tramo_actual > max_tramo_libre) {
                max_tramo_libre = tramo_actual;
            }
        } else {
            tramo_actual = 0;
        }
    }

    if (total_libres == 0) {
        return 0;
    }
    return total_libres - max_tramo_libre;
}

// Función para calcular estadísticas de la simulación
void calcular_estadisticas(const Disco *disco, EstadoSimulacion *estado, EstadisticasSimulacion *stats) {
    if (!stats) return;

    stats->bloques_totales = 0;
    stats->bloques_ocupados = 0;
    stats->bloques_libres = 0;
    stats->bloques_fragmentacion_externa = 0;
    stats->eventos_creacion = 0;
    stats->eventos_eliminacion = 0;
    stats->eventos_acceso = 0;
    stats->fallos_asignacion = 0;
    stats->total_accesos_disco = 0;
    stats->promedio_accesos = 0.0;
    stats->detenida_por_fragmentacion = false;

    if (disco && disco->bloques && disco->total_bloques > 0) {
        stats->bloques_totales = disco->total_bloques;
        for (int i = 0; i < disco->total_bloques; i++) {
            if (disco->bloques[i].ocupado) {
                stats->bloques_ocupados++;
            } else {
                stats->bloques_libres++;
            }
        }
        stats->bloques_fragmentacion_externa = calcular_fragmentacion_externa_bloques(disco);
    }

    if (estado) {
        pthread_mutex_lock(&estado->mutex);
        stats->eventos_creacion = estado->eventos_creacion;
        stats->eventos_eliminacion = estado->eventos_eliminacion;
        stats->eventos_acceso = estado->eventos_acceso;
        stats->fallos_asignacion = estado->fallos_asignacion;
        stats->total_accesos_disco = estado->total_accesos_disco;
        stats->detenida_por_fragmentacion = estado->detenida_por_fragmentacion;
        pthread_mutex_unlock(&estado->mutex);
    }

    stats->promedio_accesos = (stats->eventos_acceso > 0)
        ? ((double)stats->total_accesos_disco / (double)stats->eventos_acceso)
        : 0.0;
}

void imprimir_estadisticas(const ParametrosSimulacion *params, const EstadisticasSimulacion *stats) {
    if (!params || !stats) return;

    printf("────────୨ৎ─────────\n");
    printf("\nRESUMEN DE SIMULACION\n");
    printf("⋆˚꩜｡Mecanismo de asignacion : %s\n", nombre_mecanismo(params->mecanismo));
    printf(".ᐟTamano de disco        : %d MB (%d KB por bloque)\n", params->tamano_disco_mb, params->tamano_bloque_kb);
    printf("˚˖𓍢ִ໋❀Bloques totales        : %d\n", stats->bloques_totales);
    printf("𐔌՞. .՞𐦯Bloques ocupados       : %d\n", stats->bloques_ocupados);
    printf("⢏⢢⣀⡔⡹Bloques libres         : %d\n", stats->bloques_libres);
    printf("૮₍ ´ ꒳ `₎აFrag. externa (bloques): %d\n", stats->bloques_fragmentacion_externa);
    printf("૮ ྀིᴗ͈ . ᴗ͈ ྀིაCreaciones exitosas    : %d\n", stats->eventos_creacion);
    printf("˙𐃷˙Eliminaciones          : %d\n", stats->eventos_eliminacion);
    printf("°❀⋆.ೃ࿔*:･Eventos de acceso      : %d\n", stats->eventos_acceso);
    printf("ᡕᠵデᡁ᠊╾━Accesos totales disco  : %d\n", stats->total_accesos_disco);
    printf("✦Promedio accesos/bloque  : %.2f\n", stats->promedio_accesos);
    printf("ㅤ ׅ 𝄂𝄚𝅦𝄚𝄞𝅄ㅤFallos de asignacion   : %d\n", stats->fallos_asignacion);
    printf("˚.🎀༘⋆Corte por fragmentacion: %s\n", stats->detenida_por_fragmentacion ? "Si" : "No");
    printf("▶︎ •၊၊||၊|။||||။၊|• 0:20\n");
    printf("꒷꒦︶꒷꒦︶ ๋ ࣭ ⭑꒷꒦︶꒷꒦︶ ๋ ࣭ ⭑꒷꒦︶꒷꒦︶ ๋ ࣭ ⭑\n");
}