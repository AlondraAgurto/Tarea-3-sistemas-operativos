#ifndef PARAMETROS_H
#define PARAMETROS_H

#include <stdbool.h>

typedef enum {
    MEC_CONTIGUA,
    MEC_ENLAZADA,
    MEC_INDEXADA
} MecanismoAsignacion;

typedef struct {
    int tamano_disco_mb;           // Tamaño del disco en megabytes ingresado por input
    int tamano_bloque_kb;          // Tamaño de cada bloque en kilobytes ingresado por input
    int total_bloques;             // Cantidad total de bloques calculada según MB y KB
    MecanismoAsignacion mecanismo; // Mecanismo de asignación seleccionado
    int tam_min_archivo_kb;        // Tamaño mínimo de archivo en KB dentro del rango
    int tam_max_archivo_kb;        // Tamaño máximo de archivo en KB dentro del rango
} ParametrosSimulacion;

bool leer_y_validar_parametros(ParametrosSimulacion *params); // Lee y valida todos los parámetros desde la entrada estándar
const char* nombre_mecanismo(MecanismoAsignacion mec);         // Devuelve el nombre legible del mecanismo seleccionado

#endif