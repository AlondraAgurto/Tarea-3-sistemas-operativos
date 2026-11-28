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

// Función para contar la cantidad de bloques libres en el disco
static int contar_bloques_libres(const Disco *disco) {
    int libres = 0; // Inicializar el contador de bloques libres a 0
    if (!disco || !disco->bloques) return 0; // Verificar si el puntero al disco o a los bloques es NULL

    // Recorrer todos los bloques del disco y contar cuántos están libres (no ocupados)
    for (int i = 0; i < disco->total_bloques; i++) {
        if (!disco->bloques[i].ocupado) { // Verificar si el bloque actual no está ocupado
            libres++;
        }
    }
    return libres;
}

// Función para intentar asignar un archivo simulado al disco según el mecanismo de asignación seleccionado
static bool intentar_asignar_archivo(Disco *disco, const ParametrosSimulacion *params,
                                   ArchivoSimulado *sim, bool *posible_frag_externa) { // Verificar si el puntero a posible_frag_externa es NULL y, si no lo es, inicializarlo a false
    if (posible_frag_externa) { // Inicializar la variable de posible fragmentación externa a false
        *posible_frag_externa = false;
    }
    if (!disco || !params || !sim) return false; // Verificar si los punteros a disco, parámetros o archivo simulado son NULL

    // Calcular la cantidad de bloques necesarios para almacenar el archivo simulado, redondeando hacia arriba
    int bloques_necesarios = (sim->tamano_kb + params->tamano_bloque_kb - 1) / params->tamano_bloque_kb;
    if (bloques_necesarios <= 0) bloques_necesarios = 1;

    // Crear una estructura Archivo temporal para la asignación, copiando los datos relevantes del archivo simulado
    Archivo arch;
    sim_a_archivo(sim, &arch);
    arch.bloque_indice = -1;
    arch.cantidad_bloques = 0;
    arch.bloques_datos = NULL;

    // Intentar asignar el archivo según el mecanismo de asignación seleccionado
    bool ok = false;
    switch (params->mecanismo) { // Verificar el mecanismo de asignación seleccionado y llamar a la función correspondiente para asignar el archivo
        case MEC_CONTIGUA: // Si el mecanismo es contiguo, intentar asignar bloques contiguos en el disco para el archivo
            ok = asignar_contigua(disco, &arch, bloques_necesarios);
            if (!ok && posible_frag_externa && contar_bloques_libres(disco) >= bloques_necesarios) {
                *posible_frag_externa = true;
            }
            break;
        case MEC_ENLAZADA: // Si el mecanismo es enlazado, intentar asignar bloques enlazados en el disco para el archivo
            ok = asignar_enlazada(disco, &arch, bloques_necesarios);
            break;
        case MEC_INDEXADA: // Si el mecanismo es indexado, intentar asignar bloques en el disco para un archivo indexado específico
            ok = asignar_indexada(disco, &arch, bloques_necesarios);
            break;
        default:
            ok = false;
            break;
    }

    if (ok) { // Si la asignación fue exitosa, actualizar el archivo simulado con los datos del archivo temporal y marcarlo como asignado y activo
        archivo_a_sim(&arch, sim);
        sim->asignado = true;
        sim->activo = true;
    } else {
        free(arch.bloques_datos);
    }

    return ok;
}

// Función para procesar las eliminaciones de archivos simulados que han alcanzado su tiempo de salida
static void procesar_eliminaciones(Disco *disco, EstadoSimulacion *estado,
                                   ArchivoSimulado *archivos, int cantidad_archivos, int tiempo) {
    if (!disco || !estado || !archivos) return;
    // Recorrer todos los archivos simulados y verificar si alguno ha alcanzado su tiempo de salida
    for (int i = 0; i < cantidad_archivos; i++) {
        if (archivos[i].activo && archivos[i].asignado && tiempo >= archivos[i].tiempo_salida) {
            liberar_archivo_simulado(disco, &archivos[i]);
            estado->eventos_eliminacion++;
        }
    }
}

// Función para procesar las creaciones de nuevos archivos simulados según el tiempo actual de la simulación
static void procesar_creaciones(Disco *disco, const ParametrosSimulacion *params,
                                EstadoSimulacion *estado, ArchivoSimulado *archivos,
                                int *cantidad_archivos, int capacidad_archivos, int tiempo) {
    if (!disco || !params || !estado || !archivos || !cantidad_archivos) return;
    if (*cantidad_archivos >= capacidad_archivos) return;

    // Genera entre 0 y 2 archivos por unidad de tiempo para mantener flujo variado
    int llegadas = rand() % 3;
    for (int k = 0; k < llegadas && *cantidad_archivos < capacidad_archivos; k++) { // Verificar que la cantidad de archivos no exceda la capacidad máxima antes de crear un nuevo archivo
        int idx = *cantidad_archivos; // Obtener el índice del nuevo archivo a crear
        int rango = params->tam_max_archivo_kb - params->tam_min_archivo_kb + 1; // Calcular el rango de tamaños de archivo posibles
        int tam_kb = params->tam_min_archivo_kb + ((rango > 0) ? (rand() % rango) : 0); // Generar un tamaño de archivo aleatorio dentro del rango especificado
        int duracion = 2 + (rand() % 8); // Generar una duración aleatoria para el archivo entre 2 y 9 unidades de tiempo

        memset(&archivos[idx], 0, sizeof(ArchivoSimulado)); // Inicializar la estructura ArchivoSimulado a cero
        archivos[idx].id = idx + 1; // Asignar un ID único al archivo simulado basado en su índice
        snprintf(archivos[idx].nombre, sizeof(archivos[idx].nombre), "archivo_%d.dat", archivos[idx].id); // Generar un nombre para el archivo simulado basado en su ID
        archivos[idx].tamano_kb = tam_kb; // Asignar el tamaño del archivo simulado en KB
        archivos[idx].tiempo_llegada = tiempo; // Asignar el tiempo de llegada del archivo simulado a la hora actual de la simulación
        archivos[idx].tiempo_duracion = duracion; // Asignar la duración del archivo simulado
        archivos[idx].tiempo_salida = tiempo + duracion; // Calcular el tiempo de salida del archivo simulado sumando la duración al tiempo actual
        archivos[idx].bloque_indice = -1; // Inicializar el índice del bloque a -1 para indicar que aún no está asignado
        archivos[idx].cantidad_bloques = 0; // Inicializar la cantidad de bloques a 0
        archivos[idx].bloques_datos = NULL; // Inicializar el puntero a los bloques de datos a NULL
        archivos[idx].accesos_realizados = 0; // Inicializar el contador de accesos realizados a 0

        bool frag_externa = false; // Inicializar la variable de posible fragmentación externa a false
        if (intentar_asignar_archivo(disco, params, &archivos[idx], &frag_externa)) { // Intentar asignar el archivo simulado al disco según el mecanismo de asignación seleccionado
            estado->eventos_creacion++;
        } else { // Si la asignación falla, incrementar el contador de fallos de asignación y verificar si se debe detener la simulación por fragmentación externa
            estado->fallos_asignacion++;
            if (frag_externa && params->mecanismo == MEC_CONTIGUA) {
                estado->detenida_por_fragmentacion = true;
            }
        }
        //  Incrementar la cantidad de archivos simulados creados
        (*cantidad_archivos)++;
    }
}

// Función para procesar los accesos a archivos simulados que están activos y asignados en el disco
static void procesar_accesos(Disco *disco, const ParametrosSimulacion *params,
                             EstadoSimulacion *estado, ArchivoSimulado *archivos,
                             int cantidad_archivos) {
    if (!disco || !params || !estado || !archivos || cantidad_archivos <= 0) return; // Verificar si los punteros son NULL o si la cantidad de archivos es menor o igual a 0

    int indices_activos[256]; // Crear un arreglo para almacenar los índices de los archivos activos y asignados
    int n_activos = 0; // Inicializar el contador de archivos activos a 0
    for (int i = 0; i < cantidad_archivos && n_activos < 256; i++) { // Recorrer todos los archivos simulados y almacenar los índices de aquellos que están activos y asignados, limitando a un máximo de 256 archivos
        if (archivos[i].activo && archivos[i].asignado && archivos[i].cantidad_bloques > 0) {
            indices_activos[n_activos++] = i;
        }
    }

    if (n_activos == 0) return;

    // Generar un número aleatorio de accesos entre 1 y 3 para simular la actividad de los archivos activos
    int num_accesos = 1 + (rand() % 3);
    // Realizar los accesos a los archivos activos seleccionados aleatoriamente
    for (int a = 0; a < num_accesos; a++) {
        int elegido = indices_activos[rand() % n_activos];
        int bloque_logico = rand() % archivos[elegido].cantidad_bloques;
        int bloque_fisico = simular_acceso_archivo(disco, params, &archivos[elegido], bloque_logico);
        if (bloque_fisico >= 0) {
            estado->eventos_acceso++;
            estado->total_accesos_disco++;
        }
    }
}

// Bucle principal de la simulación por unidad de tiempo
bool ejecutar_simulacion(Disco *disco, const ParametrosSimulacion *params, EstadoSimulacion *estado) {
    if (!disco || !params || !estado) return false;

    // Definir la capacidad máxima de archivos simulados y reservar memoria para ellos
    const int CAPACIDAD_ARCHIVOS = 512;
    ArchivoSimulado *archivos = calloc((size_t)CAPACIDAD_ARCHIVOS, sizeof(ArchivoSimulado));
    if (!archivos) return false;

    // Inicializar la cantidad de archivos simulados a 0
    int cantidad_archivos = 0;

    // Bucle principal de la simulación que recorre cada unidad de tiempo hasta el tiempo máximo definido en el estado de la simulación
    for (int t = 0; t <= estado->tiempo_maximo; t++) {
        pthread_mutex_lock(&estado->mutex); // Bloquear el mutex para proteger el acceso concurrente al estado de la simulación
        estado->tiempo_actual = t; // Actualizar el tiempo actual en el estado de la simulación

        procesar_eliminaciones(disco, estado, archivos, cantidad_archivos, t); // Procesar las eliminaciones de archivos simulados que han alcanzado su tiempo de salida

        if (!estado->detenida_por_fragmentacion) { // Si la simulación no está detenida por fragmentación, procesar las creaciones de nuevos archivos simulados
            procesar_creaciones(disco, params, estado, archivos, &cantidad_archivos, CAPACIDAD_ARCHIVOS, t);
        }

        procesar_accesos(disco, params, estado, archivos, cantidad_archivos); // Procesar los accesos a archivos simulados que están activos y asignados en el disco

        bool cortar_por_frag = estado->detenida_por_fragmentacion; // Guardar el estado de detención por fragmentación antes de desbloquear el mutex
        pthread_mutex_unlock(&estado->mutex); // Desbloquear el mutex para permitir que otros hilos accedan al estado de la simulación

        if (cortar_por_frag) { // Si la simulación está detenida por fragmentación, salir del bucle principal de la simulación
            break;
        }
    }

    // Limpia cualquier archivo asignado restante y libera memoria dinámica
    for (int i = 0; i < cantidad_archivos; i++) {
        if (archivos[i].asignado) {
            liberar_archivo_simulado(disco, &archivos[i]);
        }
    }
    free(archivos); // Liberar la memoria reservada para los archivos simulados

    return true;
}