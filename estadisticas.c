#include <stdio.h>
#include <pthread.h>
#include "estadisticas.h"

// Función para calcular la fragmentación externa en bloques (bloques libres fuera del mayor tramo continuo)
static int calcular_fragmentacion_externa_bloques(const Disco *disco) {
    if (!disco || !disco->bloques || disco->total_bloques <= 0) { // Verifica que el disco y su arreglo de bloques sean válidos
        return 0; // Retorna 0 si no hay bloques válidos que evaluar
    }

    int tramo_actual = 0; // Contador de bloques libres consecutivos en el tramo actual
    int max_tramo_libre = 0; // Tamaño del mayor tramo continuo de bloques libres encontrado
    int total_libres = 0; // Total de bloques libres en todo el disco

    for (int i = 0; i < disco->total_bloques; i++) { // Recorre todos los bloques físicos del disco
        if (!disco->bloques[i].ocupado) { // Si el bloque está libre, amplía el tramo actual y suma al total libre
            total_libres++; // Incrementa el total de bloques libres
            tramo_actual++; // Incrementa el largo del tramo libre actual
            if (tramo_actual > max_tramo_libre) { // Actualiza el máximo tramo libre si corresponde
                max_tramo_libre = tramo_actual; // Guarda el nuevo máximo tramo libre
            }
        } else { // Si el bloque está ocupado, se corta el tramo libre consecutivo
            tramo_actual = 0; // Reinicia el contador del tramo libre actual
        }
    }

    if (total_libres == 0) { // Si no hay bloques libres, no hay fragmentación externa
        return 0; // Retorna 0
    }
    return total_libres - max_tramo_libre; // Retorna los bloques libres no aprovechables en un único bloque contiguo máximo
}

// Función para calcular estadísticas generales de la simulación de forma segura entre hilos
void calcular_estadisticas(const Disco *disco, EstadoSimulacion *estado, EstadisticasSimulacion *stats) {
    if (!stats) return; // Verifica que el puntero de salida de estadísticas no sea nulo

    stats->bloques_totales = 0; // Inicializa total de bloques
    stats->bloques_ocupados = 0; // Inicializa bloques ocupados
    stats->bloques_libres = 0; // Inicializa bloques libres
    stats->bloques_fragmentacion_externa = 0; // Inicializa fragmentación externa en bloques
    stats->eventos_creacion = 0; // Inicializa contador de creaciones exitosas
    stats->eventos_eliminacion = 0; // Inicializa contador de eliminaciones
    stats->eventos_acceso = 0; // Inicializa contador de eventos de acceso
    stats->fallos_asignacion = 0; // Inicializa contador de fallos de asignación
    stats->total_accesos_disco = 0; // Inicializa total de accesos a bloques del disco
    stats->promedio_accesos = 0.0; // Inicializa promedio de accesos por evento de acceso
    stats->detenida_por_fragmentacion = false; // Inicializa indicador de corte por fragmentación

    if (disco && disco->bloques && disco->total_bloques > 0) { // Calcula métricas físicas del disco si está inicializado
        stats->bloques_totales = disco->total_bloques; // Guarda la cantidad total de bloques
        for (int i = 0; i < disco->total_bloques; i++) { // Recorre el disco para contabilizar ocupados y libres
            if (disco->bloques[i].ocupado) { // Suma a ocupados si el bloque está en uso
                stats->bloques_ocupados++; // Incrementa bloques ocupados
            } else { // Suma a libres si el bloque está disponible
                stats->bloques_libres++; // Incrementa bloques libres
            }
        }
        stats->bloques_fragmentacion_externa = calcular_fragmentacion_externa_bloques(disco); // Calcula fragmentación externa en bloques
    }

    if (estado) { // Lee los contadores compartidos protegidos por mutex
        pthread_mutex_lock(&estado->mutex); // Bloquea el mutex antes de leer el estado compartido
        stats->eventos_creacion = estado->eventos_creacion; // Copia creaciones exitosas
        stats->eventos_eliminacion = estado->eventos_eliminacion; // Copia eliminaciones realizadas
        stats->eventos_acceso = estado->eventos_acceso; // Copia accesos lógicos ejecutados
        stats->fallos_asignacion = estado->fallos_asignacion; // Copia fallos de asignación
        stats->total_accesos_disco = estado->total_accesos_disco; // Copia total de accesos a bloques
        stats->detenida_por_fragmentacion = estado->detenida_por_fragmentacion; // Copia si se detuvo por fragmentación
        pthread_mutex_unlock(&estado->mutex); // Libera el mutex tras leer el estado compartido
    }

    stats->promedio_accesos = (stats->eventos_acceso > 0) // Evita división por cero si no hubo accesos
        ? ((double)stats->total_accesos_disco / (double)stats->eventos_acceso) // Calcula el promedio de accesos por lectura/acceso
        : 0.0; // Si no hubo accesos, el promedio es 0.0
}

// Función para imprimir en consola el resumen ordenado de la simulación
void imprimir_estadisticas(const ParametrosSimulacion *params, const EstadisticasSimulacion *stats) {
    if (!params || !stats) return; // Verifica que los punteros de parámetros y estadísticas sean válidos

    printf("﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌\n");
    printf("⡞⠳⣄⣀⣠⠞⢷ ֹ۪RESUMEN DE SIMULACION⡞⠳⣄⣀⣠⠞⢷ ֹ۪\n");
    printf("﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌\n");
    printf("  𑣲Mecanismo de asignacion : %s\n", nombre_mecanismo(params->mecanismo)); // Muestra el mecanismo usado
    printf("  ⋆.𐙚 ̊Tamano de disco         : %d MB (%d KB por bloque)\n", params->tamano_disco_mb, params->tamano_bloque_kb); // Muestra disco y bloque
    printf("﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌\n");
    printf("  ᡕᠵデᡁ᠊╾━Bloques totales         : %d\n", stats->bloques_totales); // Total de bloques del disco
    printf("  ✮ ⋆ ˚｡𖦹 ⋆｡°✩Bloques ocupados        : %d\n", stats->bloques_ocupados); // Bloques actualmente ocupados
    printf("  ⢏⢢⣀⡔⡹Bloques libres          : %d\n", stats->bloques_libres); // Bloques actualmente libres
    printf("  Frag. externa (bloques) : %d\n", stats->bloques_fragmentacion_externa); // Fragmentación externa en bloques
    printf("﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌\n");
    printf("  𐔌՞ ܸ.ˬ.ܸ՞𐦯Creaciones exitosas     : %d\n", stats->eventos_creacion); // Archivos creados con éxito
    printf("  .☘︎ ݁˖Eliminaciones           : %d\n", stats->eventos_eliminacion); // Archivos eliminados
    printf("  ⋆. 𐙚 ˚Eventos de acceso       : %d\n", stats->eventos_acceso); // Accesos simulados
    printf("  (˶>⩊<˶)Accesos totales disco   : %d\n", stats->total_accesos_disco); // Costo acumulado en accesos a bloques
    printf("  ୭˚. ᵎᵎPromedio accesos/acceso : %.2f\n", stats->promedio_accesos); // Promedio de accesos por evento de acceso
    printf("  ⦮ ⦯꠹Fallos de asignacion    : %d\n", stats->fallos_asignacion); // Intentos de creación fallidos
    printf("  (╥﹏╥)Corte por fragmentacion : %s\n", stats->detenida_por_fragmentacion ? "Si" : "No"); // Estado de término por fragmentación
    printf("﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌﹌\n");
}