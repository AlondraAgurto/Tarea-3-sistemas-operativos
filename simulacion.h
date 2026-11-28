#ifndef SIMULACION_H
#define SIMULACION_H

#include <stdbool.h>
#include <pthread.h>
#include "estructuras.h"
#include "disco.h"
#include "parametros.h"

typedef struct {
    int id;
    char nombre[64];
    int tamano_kb;
    int tiempo_llegada;
    int tiempo_duracion;
    int tiempo_salida;
    bool activo;
    bool asignado;
    int bloque_indice;
    int cantidad_bloques;
    int *bloques_datos;
    int accesos_realizados;
} ArchivoSimulado;

typedef struct {
    int tiempo_actual;
    int tiempo_maximo;
    int eventos_creacion;
    int eventos_eliminacion;
    int eventos_acceso;
    int fallos_asignacion;
    int total_accesos_disco;
    bool detenida_por_fragmentacion;
    pthread_mutex_t mutex;
} EstadoSimulacion;

void inicializar_simulacion(EstadoSimulacion *estado, int tiempo_maximo);
void destruir_simulacion(EstadoSimulacion *estado);
bool ejecutar_simulacion(Disco *disco, const ParametrosSimulacion *params, EstadoSimulacion *estado);

#endif