#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "simulacion.h"
#include "contigua.h"
#include "enlazada.h"
#include "indexada.h"

// Inicializa el estado general de la simulación y su mutex de sincronización
void inicializar_simulacion(EstadoSimulacion *estado, int tiempo_maximo) {
    if (!estado) return; // Verifica que el puntero de estado sea válido

    estado->tiempo_actual = 0; // Inicia el reloj lógico de simulación en 0
    estado->tiempo_maximo = (tiempo_maximo > 0) ? tiempo_maximo : 60; // Asigna límite de tiempo o 60s por defecto
    estado->eventos_creacion = 0; // Reinicia contador de creaciones exitosas
    estado->eventos_eliminacion = 0; // Reinicia contador de eliminaciones
    estado->eventos_acceso = 0; // Reinicia contador de eventos de acceso
    estado->fallos_asignacion = 0; // Reinicia contador de fallos de asignación
    estado->total_accesos_disco = 0; // Reinicia acumulado de accesos físicos a bloques
    estado->detenida_por_fragmentacion = false; // Inicializa bandera de corte por fragmentación externa
    pthread_mutex_init(&estado->mutex, NULL); // Inicializa el mutex para proteger el estado compartido
}

// Destruye el mutex asociado al estado de la simulación
void destruir_simulacion(EstadoSimulacion *estado) {
    if (!estado) return; // Evita operar sobre puntero nulo
    pthread_mutex_destroy(&estado->mutex); // Libera los recursos del mutex
}

// Copia los datos relevantes de un ArchivoSimulado hacia una estructura Archivo para los módulos de asignación/acceso
static void sim_a_archivo(const ArchivoSimulado *sim, Archivo *arch) {
    memset(arch, 0, sizeof(Archivo)); // Limpia la estructura temporal antes de rellenar
    strncpy(arch->nombre, sim->nombre, sizeof(arch->nombre) - 1); // Copia el nombre del archivo
    arch->nombre[sizeof(arch->nombre) - 1] = '\0'; // Garantiza terminación nula
    arch->tamano_kb = sim->tamano_kb; // Copia el tamaño en KB
    arch->bloque_indice = sim->bloque_indice; // Copia el bloque índice (si aplica)
    arch->cantidad_bloques = sim->cantidad_bloques; // Copia la cantidad de bloques asignados
    arch->bloques_datos = sim->bloques_datos; // Copia el puntero al arreglo de bloques de datos
}

// Sincroniza hacia ArchivoSimulado los campos asignados tras operar sobre Archivo
static void archivo_a_sim(const Archivo *arch, ArchivoSimulado *sim) {
    sim->bloque_indice = arch->bloque_indice; // Actualiza bloque índice resultante
    sim->cantidad_bloques = arch->cantidad_bloques; // Actualiza cantidad de bloques asignados
    sim->bloques_datos = arch->bloques_datos; // Actualiza puntero al arreglo de bloques de datos
}

// Libera todos los bloques ocupados en el disco y la memoria dinámica de un archivo simulado
static void liberar_archivo_simulado(Disco *disco, ArchivoSimulado *sim) {
    if (!disco || !sim || !sim->asignado) return; // Verifica validez y que el archivo esté asignado

    if (sim->bloques_datos) { // Libera cada bloque de datos en el disco y luego el arreglo
        for (int i = 0; i < sim->cantidad_bloques; i++) {
            liberar_bloque(disco, sim->bloques_datos[i]); // Marca como libre el bloque i
        }
        free(sim->bloques_datos); // Libera el arreglo dinámico de índices de bloques
        sim->bloques_datos = NULL; // Evita puntero colgante
    }

    if (sim->bloque_indice >= 0 && sim->bloque_indice < disco->total_bloques) { // Libera el bloque índice si existe
        liberar_bloque(disco, sim->bloque_indice); // Libera el bloque de índice en el disco
    }

    sim->bloque_indice = -1; // Reinicia bloque índice
    sim->cantidad_bloques = 0; // Reinicia cantidad de bloques
    sim->asignado = false; // Marca el archivo como no asignado
    sim->activo = false; // Marca el archivo como inactivo
}

// Cuenta la cantidad total de bloques libres en el disco
static int contar_bloques_libres(const Disco *disco) {
    int libres = 0; // Acumulador de bloques disponibles
    if (!disco || !disco->bloques) return 0; // Verifica estructura válida

    for (int i = 0; i < disco->total_bloques; i++) { // Recorre todos los bloques del disco
        if (!disco->bloques[i].ocupado) { // Suma si el bloque está libre
            libres++;
        }
    }
    return libres; // Devuelve total de bloques libres
}

// Intenta asignar un archivo según el mecanismo configurado y detecta posible fragmentación externa en contigua
static bool intentar_asignar_archivo(Disco *disco, const ParametrosSimulacion *params,
                                   ArchivoSimulado *sim, bool *posible_frag_externa) {
    if (posible_frag_externa) {
        *posible_frag_externa = false; // Inicializa indicador de fragmentación externa
    }
    if (!disco || !params || !sim) return false; // Verifica punteros obligatorios

    int bloques_necesarios = (sim->tamano_kb + params->tamano_bloque_kb - 1) / params->tamano_bloque_kb; // Calcula bloques requeridos (techo)
    if (bloques_necesarios <= 0) bloques_necesarios = 1; // Asegura al menos 1 bloque

    Archivo arch; // Estructura temporal compatible con las funciones de asignación
    sim_a_archivo(sim, &arch); // Carga datos iniciales del archivo simulado
    arch.bloque_indice = -1; // Limpia bloque índice antes de asignar
    arch.cantidad_bloques = 0; // Limpia cantidad de bloques antes de asignar
    arch.bloques_datos = NULL; // Limpia arreglo de bloques antes de asignar

    bool ok = false; // Resultado de la asignación
    switch (params->mecanismo) { // Selecciona el mecanismo de asignación configurado
        case MEC_CONTIGUA:
            ok = asignar_contigua(disco, &arch, bloques_necesarios); // Intenta asignación contigua
            if (!ok && posible_frag_externa && contar_bloques_libres(disco) >= bloques_necesarios) { // Si falla pero hay bloques libres suficientes, hay fragmentación externa
                *posible_frag_externa = true;
            }
            break;
        case MEC_ENLAZADA:
            ok = asignar_enlazada(disco, &arch, bloques_necesarios); // Intenta asignación enlazada
            break;
        case MEC_INDEXADA:
            ok = asignar_indexada(disco, &arch, bloques_necesarios); // Intenta asignación indexada
            break;
        default:
            ok = false; // Mecanismo no reconocido
            break;
    }

    if (ok) { // Si tuvo éxito, guarda los datos asignados en el archivo simulado
        archivo_a_sim(&arch, sim);
        sim->asignado = true;
        sim->activo = true;
    } else {
        free(arch.bloques_datos); // Libera memoria temporal si falló la asignación
    }

    return ok; // Retorna éxito o fallo
}

// Simula el acceso a un bloque lógico de un archivo y obtiene su bloque físico y costo de accesos
static int simular_acceso_archivo(Disco *disco, const ParametrosSimulacion *params,
                                  ArchivoSimulado *sim, int bloque_logico, int *accesos_out) {
    if (accesos_out) *accesos_out = 0; // Inicializa costo de accesos en 0
    if (!disco || !params || !sim || !sim->asignado || sim->cantidad_bloques <= 0) { // Valida estado del archivo y parámetros
        return -1;
    }

    int idx = bloque_logico % sim->cantidad_bloques; // Normaliza el índice lógico dentro de los bloques del archivo
    if (idx < 0) idx += sim->cantidad_bloques; // Asegura índice no negativo

    Archivo arch; // Estructura temporal para invocar la función de acceso del mecanismo
    sim_a_archivo(sim, &arch);

    int bloque_fisico = -1; // Bloque físico resultante
    int accesos_necesarios = 0; // Cantidad de accesos a disco requeridos

    switch (params->mecanismo) { // Invoca la función de acceso según el mecanismo activo
        case MEC_CONTIGUA:
            bloque_fisico = acceder_contigua(&arch, idx, params->tamano_bloque_kb, &accesos_necesarios);
            break;
        case MEC_ENLAZADA:
            bloque_fisico = acceder_enlazada(disco, &arch, idx, params->tamano_bloque_kb, &accesos_necesarios);
            break;
        case MEC_INDEXADA:
            bloque_fisico = acceder_indexada(disco, &arch, idx, params->tamano_bloque_kb, &accesos_necesarios);
            break;
        default:
            bloque_fisico = -1;
            break;
    }

    if (bloque_fisico >= 0) { // Registra el acceso si fue válido
        if (accesos_necesarios <= 0) accesos_necesarios = 1;
        if (accesos_out) *accesos_out = accesos_necesarios;
        sim->accesos_realizados++;
    }

    return bloque_fisico; // Devuelve el bloque físico accedido o -1 en error
}

// Elimina aleatoriamente uno de los archivos activos en el disco
static void procesar_eliminacion_periodica(Disco *disco, EstadoSimulacion *estado,
                                           ArchivoSimulado *archivos, int cantidad_archivos) {
    if (!disco || !estado || !archivos || cantidad_archivos <= 0) return; // Valida parámetros

    int indices_activos[512]; // Lista de índices de archivos actualmente activos
    int n_activos = 0; // Cantidad de archivos activos encontrados
    for (int i = 0; i < cantidad_archivos && n_activos < 512; i++) { // Recorre archivos registrados
        if (archivos[i].activo && archivos[i].asignado) {
            indices_activos[n_activos++] = i;
        }
    }

    if (n_activos == 0) return; // No hay archivos activos para eliminar

    int elegido = indices_activos[rand() % n_activos]; // Elige un archivo activo al azar
    liberar_archivo_simulado(disco, &archivos[elegido]); // Libera sus bloques y memoria
    estado->eventos_eliminacion++; // Incrementa el contador de eliminaciones
}

// Crea un nuevo archivo con tamaño aleatorio dentro del rango e intenta asignarlo al disco
static bool procesar_creacion_periodica(Disco *disco, const ParametrosSimulacion *params,
                                         EstadoSimulacion *estado, ArchivoSimulado *archivos,
                                         int *cantidad_archivos, int capacidad_archivos, int tiempo) {
    if (!disco || !params || !estado || !archivos || !cantidad_archivos) return true; // Valida punteros
    if (*cantidad_archivos >= capacidad_archivos) return false; // Detiene si se alcanzó la capacidad máxima del arreglo

    int idx = *cantidad_archivos; // Próxima posición disponible en el arreglo de archivos
    int rango = params->tam_max_archivo_kb - params->tam_min_archivo_kb + 1; // Rango de tamaños posibles en KB
    int tam_kb = params->tam_min_archivo_kb + ((rango > 0) ? (rand() % rango) : 0); // Tamaño aleatorio dentro del rango

    memset(&archivos[idx], 0, sizeof(ArchivoSimulado)); // Inicializa la entrada del nuevo archivo
    archivos[idx].id = idx + 1; // Asigna identificador correlativo
    snprintf(archivos[idx].nombre, sizeof(archivos[idx].nombre), "archivo_%d.dat", archivos[idx].id); // Asigna nombre estándar
    archivos[idx].tamano_kb = tam_kb; // Asigna tamaño en KB
    archivos[idx].tiempo_llegada = tiempo; // Registra instante de creación
    archivos[idx].bloque_indice = -1; // Inicializa bloque índice en -1
    archivos[idx].cantidad_bloques = 0; // Inicializa cantidad de bloques en 0
    archivos[idx].bloques_datos = NULL; // Inicializa puntero de bloques en NULL
    archivos[idx].accesos_realizados = 0; // Inicializa contador de accesos del archivo

    bool frag_externa = false; // Indica si el fallo en contigua se debe a fragmentación externa
    if (intentar_asignar_archivo(disco, params, &archivos[idx], &frag_externa)) { // Si se asigna con éxito, actualiza métricas
        estado->eventos_creacion++;
        (*cantidad_archivos)++;
        printf("[t=%ds] Creado '%s' (%d KB, %d bloques)\n",
               tiempo, archivos[idx].nombre, archivos[idx].tamano_kb, archivos[idx].cantidad_bloques);
        return true;
    }

    estado->fallos_asignacion++; // Registra el fallo de asignación
    if (frag_externa && params->mecanismo == MEC_CONTIGUA) { // Marca corte por fragmentación externa si aplica
        estado->detenida_por_fragmentacion = true;
        printf("[t=%ds] Simulacion detenida por fragmentacion externa al intentar asignar '%s' (%d KB).\n",
               tiempo, archivos[idx].nombre, archivos[idx].tamano_kb);
    } else { // Corte por falta de espacio disponible o incapacidad de asignar
        printf("[t=%ds] Simulacion detenida por espacio insuficiente al intentar asignar '%s' (%d KB).\n",
               tiempo, archivos[idx].nombre, archivos[idx].tamano_kb);
    }
    return false; // Indica que la simulación debe detenerse
}

// Selecciona un archivo activo al azar y simula el acceso a uno de sus bloques lógicos
static void procesar_acceso_periodico(Disco *disco, const ParametrosSimulacion *params,
                                      EstadoSimulacion *estado, ArchivoSimulado *archivos,
                                      int cantidad_archivos, int tiempo) {
    if (!disco || !params || !estado || !archivos || cantidad_archivos <= 0) return; // Valida parámetros

    int indices_activos[512]; // Lista de índices de archivos activos con bloques asignados
    int n_activos = 0; // Cantidad de archivos candidatos
    for (int i = 0; i < cantidad_archivos && n_activos < 512; i++) { // Recorre archivos existentes
        if (archivos[i].activo && archivos[i].asignado && archivos[i].cantidad_bloques > 0) {
            indices_activos[n_activos++] = i;
        }
    }

    if (n_activos == 0) return; // Si no hay archivos activos, no se realiza acceso

    int elegido = indices_activos[rand() % n_activos]; // Selecciona un archivo activo al azar
    int bloque_logico = rand() % archivos[elegido].cantidad_bloques; // Elige un bloque lógico dentro del archivo
    int accesos_necesarios = 0; // Contador de accesos físicos requeridos
    int bloque_fisico = simular_acceso_archivo(disco, params, &archivos[elegido],
                                               bloque_logico, &accesos_necesarios); // Resuelve bloque físico y costo
    if (bloque_fisico >= 0) { // Actualiza métricas y muestra log si el acceso fue válido
        estado->eventos_acceso++;
        estado->total_accesos_disco += accesos_necesarios;
        printf("[t=%ds] Acceso a '%s' | pos logica: %d | bloque fisico: %d | accesos: %d\n",
               tiempo, archivos[elegido].nombre, bloque_logico, bloque_fisico, accesos_necesarios);
    }
}

// Ejecuta el bucle temporal de la simulación hasta tiempo_maximo o hasta detenerse por falta de espacio/fragmentación
bool ejecutar_simulacion(Disco *disco, const ParametrosSimulacion *params, EstadoSimulacion *estado) {
    if (!disco || !params || !estado) return false; // Verifica punteros obligatorios

    const int CAPACIDAD_ARCHIVOS = 512; // Capacidad máxima de archivos rastreados en la simulación
    ArchivoSimulado *archivos = calloc((size_t)CAPACIDAD_ARCHIVOS, sizeof(ArchivoSimulado)); // Reserva tabla de archivos simulados
    if (!archivos) return false; // Falla si no hay memoria suficiente

    int cantidad_archivos = 0; // Cantidad de archivos creados hasta el momento
    bool detener_simulacion = false; // Bandera para salir anticipadamente del bucle temporal

    for (int t = 0; t <= estado->tiempo_maximo; t++) { // Avanza el tiempo lógico segundo a segundo
        pthread_mutex_lock(&estado->mutex); // Protege el acceso al estado compartido y al disco en este ciclo
        estado->tiempo_actual = t; // Actualiza el tiempo actual

        if (t >= 30 && ((t - 30) % 5 == 0)) { // A partir de t=30, cada 5s elimina un archivo y accede a otro
            procesar_eliminacion_periodica(disco, estado, archivos, cantidad_archivos);
            procesar_acceso_periodico(disco, params, estado, archivos, cantidad_archivos, t);
        }

        if (t % 2 == 0) { // Cada 2s intenta crear y asignar un nuevo archivo
            if (!procesar_creacion_periodica(disco, params, estado, archivos,
                                             &cantidad_archivos, CAPACIDAD_ARCHIVOS, t)) {
                detener_simulacion = true; // Detiene la simulación si falla la creación
            }
        }

        pthread_mutex_unlock(&estado->mutex); // Libera el mutex al terminar el paso temporal

        if (detener_simulacion) { // Sale del bucle si se activó la condición de detención
            break;
        }
    }

    for (int i = 0; i < cantidad_archivos; i++) { // Libera cualquier archivo activo restante al finalizar
        if (archivos[i].activo && archivos[i].asignado) {
            liberar_archivo_simulado(disco, &archivos[i]);
        }
    }

    free(archivos); // Libera el arreglo de archivos simulados
    return true; // Simulación finalizada correctamente
}