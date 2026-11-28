#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "simulacion.h"
#include "contigua.h"
#include "enlazada.h"
#include "indexada.h"

// Función para inicializar el estado de la simulación
void inicializar_simulacion(EstadoSimulacion *estado, int tiempo_maximo) {
    if (!estado) return; // Verifica que el puntero no sea NULL

    // Inicializa los campos del estado de la simulación
    estado->tiempo_actual = 0;
    estado->tiempo_maximo = (tiempo_maximo > 0) ? tiempo_maximo : 60;
    estado->eventos_creacion = 0;
    estado->eventos_eliminacion = 0;
    estado->eventos_acceso = 0;
    estado->fallos_asignacion = 0;
    estado->total_accesos_disco = 0;
    estado->detenida_por_fragmentacion = false;
    pthread_mutex_init(&estado->mutex, NULL); 
}

// Función para destruir el estado de la simulación y liberar recursos
void destruir_simulacion(EstadoSimulacion *estado) {
    if (!estado) return;
    pthread_mutex_destroy(&estado->mutex);
}

// Función para ejecutar la simulación del sistema de archivos
static void sim_a_archivo(const ArchivoSimulado *sim, Archivo *arch) {
    memset(arch, 0, sizeof(Archivo));
    strncpy(arch->nombre, sim->nombre, sizeof(arch->nombre) - 1);
    arch->nombre[sizeof(arch->nombre) - 1] = '\0';
    arch->tamano_kb = sim->tamano_kb;
    arch->bloque_indice = sim->bloque_indice;
    arch->cantidad_bloques = sim->cantidad_bloques;
    arch->bloques_datos = sim->bloques_datos;
}

// Función para convertir un archivo simulado a un archivo real
static void archivo_a_sim(const Archivo *arch, ArchivoSimulado *sim) {
    sim->bloque_indice = arch->bloque_indice;
    sim->cantidad_bloques = arch->cantidad_bloques;
    sim->bloques_datos = arch->bloques_datos;
}

// Función para liberar un archivo simulado y sus bloques asociados en el disco
static void liberar_archivo_simulado(Disco *disco, ArchivoSimulado *sim) {
    if (!disco || !sim || !sim->asignado) return; // Verifica que los punteros no sean NULL y que el archivo esté asignado

    if (sim->bloques_datos) { // Verifica si hay bloques de datos asignados
        for (int i = 0; i < sim->cantidad_bloques; i++) {
            liberar_bloque(disco, sim->bloques_datos[i]);
        }
        free(sim->bloques_datos);
        sim->bloques_datos = NULL;
    }

    // Libera el bloque índice si está asignado
    if (sim->bloque_indice >= 0 && sim->bloque_indice < disco->total_bloques) {
        liberar_bloque(disco, sim->bloque_indice);
    }

    // Reinicia los campos del archivo simulado para indicar que ya no está asignado
    sim->bloque_indice = -1;
    sim->cantidad_bloques = 0;
    sim->asignado = false;
    sim->activo = false;
}

// Función para contar la cantidad de bloques libres en el disco
static int contar_bloques_libres(const Disco *disco) {
    int libres = 0; //  Inicializa el contador de bloques libres
    if (!disco || !disco->bloques) return 0;

    // Itera sobre todos los bloques del disco y cuenta cuántos están libres
    for (int i = 0; i < disco->total_bloques; i++) {
        if (!disco->bloques[i].ocupado) {
            libres++;
        }
    }
    return libres;
}

// Función para intentar asignar un archivo simulado al disco según el mecanismo de asignación seleccionado
static bool intentar_asignar_archivo(Disco *disco, const ParametrosSimulacion *params,
                                   ArchivoSimulado *sim, bool *posible_frag_externa) {
    if (posible_frag_externa) { // Verifica si el puntero es válido y lo inicializa a false
        *posible_frag_externa = false;
    }
    if (!disco || !params || !sim) return false; // Verifica que los punteros no sean NULL

    // Calcula la cantidad de bloques necesarios para almacenar el archivo simulado, redondeando hacia arriba
    int bloques_necesarios = (sim->tamano_kb + params->tamano_bloque_kb - 1) / params->tamano_bloque_kb;
    if (bloques_necesarios <= 0) bloques_necesarios = 1;

    // Crea un archivo temporal para la asignación y lo inicializa con los datos del archivo simulado
    Archivo arch;
    sim_a_archivo(sim, &arch);
    arch.bloque_indice = -1;
    arch.cantidad_bloques = 0;
    arch.bloques_datos = NULL;

    // Intenta asignar el archivo al disco según el mecanismo de asignación seleccionado
    bool ok = false;
    switch (params->mecanismo) { // Verifica el mecanismo de asignación seleccionado y llama a la función correspondiente para asignar el archivo
        case MEC_CONTIGUA: // Intenta asignar bloques contiguos en el disco para el archivo
            ok = asignar_contigua(disco, &arch, bloques_necesarios);
            if (!ok && posible_frag_externa && contar_bloques_libres(disco) >= bloques_necesarios) {
                *posible_frag_externa = true;
            }
            break;
        case MEC_ENLAZADA: // Intenta asignar bloques enlazados en el disco para el archivo
            ok = asignar_enlazada(disco, &arch, bloques_necesarios);
            break;
        case MEC_INDEXADA: // Intenta asignar bloques en el disco para un archivo indexado específico
            ok = asignar_indexada(disco, &arch, bloques_necesarios);
            break;
        default: // Si el mecanismo de asignación no es válido, establece ok en false
            ok = false;
            break;
    }

    // Si la asignación fue exitosa, actualiza el archivo simulado con los datos del archivo temporal y marca el archivo como asignado y activo. Si la asignación falló, libera la memoria de los bloques de datos del archivo temporal.
    if (ok) {
        archivo_a_sim(&arch, sim);
        sim->asignado = true;
        sim->activo = true;
    } else {
        free(arch.bloques_datos);
    }

    return ok;
}

// Función para simular el acceso a un bloque lógico de un archivo simulado en el disco
static int simular_acceso_archivo(Disco *disco, const ParametrosSimulacion *params,
                                  ArchivoSimulado *sim, int bloque_logico, int *accesos_out) {
    if (accesos_out) *accesos_out = 0;
    if (!disco || !params || !sim || !sim->asignado || sim->cantidad_bloques <= 0) {
        return -1;
    }

    // Calcula el índice del bloque lógico dentro del archivo simulado, asegurándose de que esté dentro del rango válido
    int idx = bloque_logico % sim->cantidad_bloques;
    if (idx < 0) idx += sim->cantidad_bloques;

    // Crea un archivo temporal para el acceso y lo inicializa con los datos del archivo simulado
    Archivo arch;
    sim_a_archivo(sim, &arch);

    // Inicializa las variables para almacenar el bloque físico resultante y la cantidad de accesos necesarios
    int bloque_fisico = -1;
    int accesos_necesarios = 0;

    // Selecciona la función de acceso correspondiente según el mecanismo de asignación seleccionado y llama a la función para acceder al bloque lógico del archivo temporal
    switch (params->mecanismo) {
        case MEC_CONTIGUA: // Accede a un bloque específico de un archivo contiguo en el disco
            bloque_fisico = acceder_contigua(&arch, idx, params->tamano_bloque_kb, &accesos_necesarios);
            break;
        case MEC_ENLAZADA: // Accede a un bloque lógico siguiendo los punteros enlazados
            bloque_fisico = acceder_enlazada(disco, &arch, idx, params->tamano_bloque_kb, &accesos_necesarios);
            break;
        case MEC_INDEXADA: // Accede a un bloque específico de un archivo indexado en el disco
            bloque_fisico = acceder_indexada(disco, &arch, idx, params->tamano_bloque_kb, &accesos_necesarios);
            break;
        default: // Si el mecanismo de asignación no es válido, establece bloque_fisico en -1
            bloque_fisico = -1;
            break;
    }

    // Si el acceso fue exitoso, actualiza la cantidad de accesos realizados en el archivo simulado y devuelve el bloque físico resultante. Si el acceso falló, devuelve -1.
    if (bloque_fisico >= 0) {
        if (accesos_necesarios <= 0) accesos_necesarios = 1;
        if (accesos_out) *accesos_out = accesos_necesarios;
        sim->accesos_realizados++;
    }

    return bloque_fisico;
}

// Función para procesar la eliminación periódica de archivos simulados en el disco
static void procesar_eliminacion_periodica(Disco *disco, EstadoSimulacion *estado,
                                           ArchivoSimulado *archivos, int cantidad_archivos) {
    if (!disco || !estado || !archivos || cantidad_archivos <= 0) return;
    
    // Crea un arreglo para almacenar los índices de los archivos activos y asignados, y cuenta cuántos hay
    int indices_activos[512];
    int n_activos = 0;
    for (int i = 0; i < cantidad_archivos && n_activos < 512; i++) {
        if (archivos[i].activo && archivos[i].asignado) {
            indices_activos[n_activos++] = i;
        }
    }

    // Si no hay archivos activos, la función termina sin hacer nada
    if (n_activos == 0) return;

    // Selecciona un archivo activo al azar y lo libera del disco, actualizando el contador de eventos de eliminación en el estado de la simulación
    int elegido = indices_activos[rand() % n_activos];
    liberar_archivo_simulado(disco, &archivos[elegido]);
    estado->eventos_eliminacion++;
}

// Función para procesar la creación periódica de archivos simulados en el disco
static bool procesar_creacion_periodica(Disco *disco, const ParametrosSimulacion *params,
                                         EstadoSimulacion *estado, ArchivoSimulado *archivos,
                                         int *cantidad_archivos, int capacidad_archivos, int tiempo) {
    if (!disco || !params || !estado || !archivos || !cantidad_archivos) return true;
    if (*cantidad_archivos >= capacidad_archivos) return false;

    // Calcula el tamaño del archivo a crear dentro del rango especificado en los parámetros de simulación
    int idx = *cantidad_archivos;
    int rango = params->tam_max_archivo_kb - params->tam_min_archivo_kb + 1;
    int tam_kb = params->tam_min_archivo_kb + ((rango > 0) ? (rand() % rango) : 0);

    // Inicializa un nuevo archivo simulado con los datos calculados y lo intenta asignar al disco según el mecanismo de asignación seleccionado. Si la asignación es exitosa, actualiza el contador de eventos de creación y la cantidad de archivos. Si la asignación falla, actualiza el contador de fallos de asignación y verifica si la simulación debe detenerse por fragmentación externa.
    memset(&archivos[idx], 0, sizeof(ArchivoSimulado));
    archivos[idx].id = idx + 1;
    snprintf(archivos[idx].nombre, sizeof(archivos[idx].nombre), "archivo_%d.dat", archivos[idx].id);
    archivos[idx].tamano_kb = tam_kb;
    archivos[idx].tiempo_llegada = tiempo;
    archivos[idx].bloque_indice = -1;
    archivos[idx].cantidad_bloques = 0;
    archivos[idx].bloques_datos = NULL;
    archivos[idx].accesos_realizados = 0;

    // Intenta asignar el archivo simulado al disco y verifica si hay fragmentación externa
    bool frag_externa = false;
    if (intentar_asignar_archivo(disco, params, &archivos[idx], &frag_externa)) {
        estado->eventos_creacion++;
        (*cantidad_archivos)++;
        return true;
    }

    // Si la asignación falla, actualiza el contador de fallos de asignación y verifica si la simulación debe detenerse por fragmentación externa
    estado->fallos_asignacion++;
    if (frag_externa && params->mecanismo == MEC_CONTIGUA) {
        estado->detenida_por_fragmentacion = true;
    }
    return false;
}

// Función para procesar el acceso periódico a archivos simulados en el disco
static void procesar_acceso_periodico(Disco *disco, const ParametrosSimulacion *params,
                                      EstadoSimulacion *estado, ArchivoSimulado *archivos,
                                      int cantidad_archivos, int tiempo) {
    if (!disco || !params || !estado || !archivos || cantidad_archivos <= 0) return;

    // Crea un arreglo para almacenar los índices de los archivos activos y asignados, y cuenta cuántos hay
    int indices_activos[512];
    int n_activos = 0;
    for (int i = 0; i < cantidad_archivos && n_activos < 512; i++) {
        if (archivos[i].activo && archivos[i].asignado && archivos[i].cantidad_bloques > 0) {
            indices_activos[n_activos++] = i;
        }
    }

    if (n_activos == 0) return;

    // Selecciona un archivo activo al azar y un bloque lógico al azar dentro de ese archivo, y simula el acceso al bloque lógico del archivo simulado en el disco. Si el acceso es exitoso, actualiza el contador de eventos de acceso y la cantidad total de accesos al disco en el estado de la simulación, e imprime información sobre el acceso realizado.
    int elegido = indices_activos[rand() % n_activos];
    int bloque_logico = rand() % archivos[elegido].cantidad_bloques;
    int accesos_necesarios = 0;
    int bloque_fisico = simular_acceso_archivo(disco, params, &archivos[elegido],
                                               bloque_logico, &accesos_necesarios);
    if (bloque_fisico >= 0) {
        estado->eventos_acceso++;
        estado->total_accesos_disco += accesos_necesarios;
        printf("[t=%ds] Acceso a '%s' | pos logica: %d | bloque fisico: %d | accesos: %d\n",
               tiempo, archivos[elegido].nombre, bloque_logico, bloque_fisico, accesos_necesarios);
    }
}

// Función principal para ejecutar la simulación del sistema de archivos
bool ejecutar_simulacion(Disco *disco, const ParametrosSimulacion *params, EstadoSimulacion *estado) {
    if (!disco || !params || !estado) return false;

    // Define la capacidad máxima de archivos simulados y crea un arreglo dinámico para almacenarlos
    const int CAPACIDAD_ARCHIVOS = 512;
    ArchivoSimulado *archivos = calloc((size_t)CAPACIDAD_ARCHIVOS, sizeof(ArchivoSimulado));
    if (!archivos) return false;

    // Inicializa la cantidad de archivos simulados y una bandera para detener la simulación en caso de fragmentación externa
    int cantidad_archivos = 0;
    bool detener_simulacion = false;

    // Bucle principal de la simulación, que itera desde el tiempo 0 hasta el tiempo máximo especificado en el estado de la simulación
    for (int t = 0; t <= estado->tiempo_maximo; t++) {
        pthread_mutex_lock(&estado->mutex);
        estado->tiempo_actual = t;

        if (t >= 30 && ((t - 30) % 5 == 0)) {
            procesar_eliminacion_periodica(disco, estado, archivos, cantidad_archivos);
            procesar_acceso_periodico(disco, params, estado, archivos, cantidad_archivos, t);
        }

        if (t % 2 == 0) {
            if (!procesar_creacion_periodica(disco, params, estado, archivos,
                                             &cantidad_archivos, CAPACIDAD_ARCHIVOS, t)) {
                detener_simulacion = true;
            }
        }

        pthread_mutex_unlock(&estado->mutex);

        if (detener_simulacion) {
            break;
        }
    }

    for (int i = 0; i < cantidad_archivos; i++) {
        if (archivos[i].asignado) {
            liberar_archivo_simulado(disco, &archivos[i]);
        }
    }
    free(archivos);

    return true;
}