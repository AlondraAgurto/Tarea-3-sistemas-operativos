#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "simulacion.h"
#include "contigua.h"
#include "enlazada.h"
#include "indexada.h"

// Función para inicializar el estado de la simulación
void inicializar_simulacion(EstadoSimulacion *estado, int tiempo_maximo) {
    if (!estado) return; // Verificar si el puntero es NULL

    // Inicializar los campos del estado de la simulación
    estado->tiempo_actual = 0;  // Inicializar el tiempo actual a 0
    estado->tiempo_maximo = (tiempo_maximo > 0) ? tiempo_maximo : 30; // Establecer el tiempo máximo de la simulación, con un valor predeterminado de 30 si el proporcionado es inválido
    estado->eventos_creacion = 0; // Inicializar el contador de eventos de creación a 0
    estado->eventos_eliminacion = 0; // Inicializar el contador de eventos de eliminación a 0
    estado->eventos_acceso = 0; // Inicializar el contador de eventos de acceso a 0
    estado->fallos_asignacion = 0; //  Inicializar el contador de fallos de asignación a 0
    estado->total_accesos_disco = 0; // Inicializar el contador de accesos totales al disco a 0
    estado->detenida_por_fragmentacion = false; // Inicializar la bandera de detención por fragmentación a false
    pthread_mutex_init(&estado->mutex, NULL); // Inicializar el mutex para proteger el acceso concurrente al estado de la simulación
}

// Función para destruir el estado de la simulación y liberar recursos
void destruir_simulacion(EstadoSimulacion *estado) {
    if (!estado) return;
    pthread_mutex_destroy(&estado->mutex);
}

// Función para ejecutar la simulación
static void sim_a_archivo(const ArchivoSimulado *sim, Archivo *arch) {
    memset(arch, 0, sizeof(Archivo)); // Inicializar la estructura Archivo a cero
    strncpy(arch->nombre, sim->nombre, sizeof(arch->nombre) - 1); // Copiar el nombre del archivo desde la estructura ArchivoSimulado a Archivo, asegurando que no se desborde el buffer
    arch->nombre[sizeof(arch->nombre) - 1] = '\0'; // Asegurar que la cadena esté terminada en nulo
    arch->tamano_kb = sim->tamano_kb; // Copiar el tamaño del archivo en KB desde la estructura ArchivoSimulado a Archivo
    arch->bloque_indice = sim->bloque_indice; // Copiar el índice del bloque desde la estructura ArchivoSimulado a Archivo
    arch->cantidad_bloques = sim->cantidad_bloques; // Copiar la cantidad de bloques desde la estructura ArchivoSimulado a Archivo
    arch->bloques_datos = sim->bloques_datos; // Copiar el puntero a los bloques de datos desde la estructura ArchivoSimulado a Archivo
}

// Función para convertir una estructura Archivo a una estructura ArchivoSimulado
static void archivo_a_sim(const Archivo *arch, ArchivoSimulado *sim) {
    sim->bloque_indice = arch->bloque_indice; // Copiar el índice del bloque desde la estructura Archivo a ArchivoSimulado
    sim->cantidad_bloques = arch->cantidad_bloques; // Copiar la cantidad de bloques desde la estructura Archivo a ArchivoSimulado
    sim->bloques_datos = arch->bloques_datos; // Copiar el puntero a los bloques de datos desde la estructura Archivo a ArchivoSimulado
}

// Función para liberar los recursos asociados a un archivo simulado
static void liberar_archivo_simulado(Disco *disco, ArchivoSimulado *sim) {
    if (!disco || !sim || !sim->asignado) return; // Verificar si los punteros son NULL o si el archivo no está asignado

    // Liberar los bloques de datos asociados al archivo simulado
    if (sim->bloques_datos) {
        for (int i = 0; i < sim->cantidad_bloques; i++) {
            liberar_bloque(disco, sim->bloques_datos[i]);
        }
        free(sim->bloques_datos);
        sim->bloques_datos = NULL;
    }

    // Liberar el bloque índice si está asignado
    if (sim->bloque_indice >= 0 && sim->bloque_indice < disco->total_bloques) {
        liberar_bloque(disco, sim->bloque_indice);
    }

    // Reiniciar los campos del archivo simulado
    sim->bloque_indice = -1; // Reiniciar el índice del bloque a -1 para indicar que no está asignado
    sim->cantidad_bloques = 0; // Reiniciar la cantidad de bloques a 0
    sim->asignado = false; // Marcar el archivo simulado como no asignado
    sim->activo = false; // Marcar el archivo simulado como inactivo
}