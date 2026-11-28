#include <stdio.h>
#include <pthread.h>
#include "estadisticas.h"

// Función para calcular la fragmentación externa en bloques
static int calcular_fragmentacion_externa_bloques(const Disco *disco) {
    if (!disco || !disco->bloques || disco->total_bloques <= 0) { // Validación de punteros nulos y tamaño de disco
        return 0;
    }

    // Variables para rastrear el tramo actual de bloques libres y el máximo tramo encontrado
    int tramo_actual = 0;
    int max_tramo_libre = 0;
    int total_libres = 0;

    // Recorremos todos los bloques del disco
    for (int i = 0; i < disco->total_bloques; i++) {
        if (!disco->bloques[i].ocupado) { // Si el bloque no está ocupado, incrementamos el contador de bloques libres y el tramo actual
            total_libres++; // Incrementar el contador de bloques libres
            tramo_actual++; // Incrementar el tramo actual de bloques libres
            if (tramo_actual > max_tramo_libre) { // Actualizar el máximo tramo de bloques libres si el tramo actual es mayor
                max_tramo_libre = tramo_actual;
            }
        } else { // Si el bloque está ocupado, reiniciamos el tramo actual a 0
            tramo_actual = 0;
        }
    }

    // Si no hay bloques libres, la fragmentación externa es 0. De lo contrario, calculamos la fragmentación externa como la diferencia entre el total de bloques libres y el máximo tramo de bloques libres.
    if (total_libres == 0) {
        return 0;
    }
    return total_libres - max_tramo_libre;
}

// Función para calcular estadísticas de la simulación
void calcular_estadisticas(const Disco *disco, EstadoSimulacion *estado, EstadisticasSimulacion *stats) {
    if (!stats) return; //  Verificar si el puntero de estadísticas es NULL

    // Inicializar todas las estadísticas a cero
    stats->bloques_totales = 0;
    stats->bloques_ocupados = 0;
    stats->bloques_libres = 0;
    stats->bloques_fragmentacion_externa = 0;
    stats->eventos_creacion = 0;
    stats->eventos_eliminacion = 0;
    stats->eventos_acceso = 0;
    stats->fallos_asignacion = 0;
    stats->total_accesos_disco = 0;
    stats->detenida_por_fragmentacion = false;

    // Si el disco es válido, calculamos los bloques totales, ocupados, libres y la fragmentación externa
    if (disco && disco->bloques && disco->total_bloques > 0) {
        stats->bloques_totales = disco->total_bloques; // Asignar el número total de bloques del disco a las estadísticas
        for (int i = 0; i < disco->total_bloques; i++) { // Recorrer todos los bloques del disco y contar cuántos están ocupados y cuántos están libres
            if (disco->bloques[i].ocupado) { // Si el bloque está ocupado, incrementamos el contador de bloques ocupados
                stats->bloques_ocupados++;
            } else { // Si el bloque está libre, incrementamos el contador de bloques libres
                stats->bloques_libres++;
            }
        }
        // Calcular la fragmentación externa en bloques utilizando la función auxiliar
        stats->bloques_fragmentacion_externa = calcular_fragmentacion_externa_bloques(disco);
    }

    // Si el estado de la simulación es válido, copiamos los eventos y la bandera de detención por fragmentación a las estadísticas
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
    printf("ㅤ ׅ 𝄂𝄚𝅦𝄚𝄞𝅄ㅤFallos de asignacion   : %d\n", stats->fallos_asignacion);
    printf("˚.🎀༘⋆Corte por fragmentacion: %s\n", stats->detenida_por_fragmentacion ? "Si" : "No");
    printf("▶︎ •၊၊||၊|။||||။‌‌‌‌‌၊|• 0:20\n");
    printf("꒷꒦︶꒷꒦︶ ๋ ࣭ ⭑꒷꒦︶꒷꒦︶ ๋ ࣭ ⭑꒷꒦︶꒷꒦︶ ๋ ࣭ ⭑\n");
}