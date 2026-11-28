#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "simulacion.h"
#include "contigua.h"
#include "enlazada.h"
#include "indexada.h"

void inicializar_simulacion(EstadoSimulacion *estado, int tiempo_maximo) {
    if (!estado) return;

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

void destruir_simulacion(EstadoSimulacion *estado) {
    if (!estado) return;
    pthread_mutex_destroy(&estado->mutex);
}

static void sim_a_archivo(const ArchivoSimulado *sim, Archivo *arch) {
    memset(arch, 0, sizeof(Archivo));
    strncpy(arch->nombre, sim->nombre, sizeof(arch->nombre) - 1);
    arch->nombre[sizeof(arch->nombre) - 1] = '\0';
    arch->tamano_kb = sim->tamano_kb;
    arch->bloque_indice = sim->bloque_indice;
    arch->cantidad_bloques = sim->cantidad_bloques;
    arch->bloques_datos = sim->bloques_datos;
}

static void archivo_a_sim(const Archivo *arch, ArchivoSimulado *sim) {
    sim->bloque_indice = arch->bloque_indice;
    sim->cantidad_bloques = arch->cantidad_bloques;
    sim->bloques_datos = arch->bloques_datos;
}

static void liberar_archivo_simulado(Disco *disco, ArchivoSimulado *sim) {
    if (!disco || !sim || !sim->asignado) return;

    if (sim->bloques_datos) {
        for (int i = 0; i < sim->cantidad_bloques; i++) {
            liberar_bloque(disco, sim->bloques_datos[i]);
        }
        free(sim->bloques_datos);
        sim->bloques_datos = NULL;
    }

    if (sim->bloque_indice >= 0 && sim->bloque_indice < disco->total_bloques) {
        liberar_bloque(disco, sim->bloque_indice);
    }

    sim->bloque_indice = -1;
    sim->cantidad_bloques = 0;
    sim->asignado = false;
    sim->activo = false;
}

static int contar_bloques_libres(const Disco *disco) {
    int libres = 0;
    if (!disco || !disco->bloques) return 0;

    for (int i = 0; i < disco->total_bloques; i++) {
        if (!disco->bloques[i].ocupado) {
            libres++;
        }
    }
    return libres;
}

static bool intentar_asignar_archivo(Disco *disco, const ParametrosSimulacion *params,
                                   ArchivoSimulado *sim, bool *posible_frag_externa) {
    if (posible_frag_externa) {
        *posible_frag_externa = false;
    }
    if (!disco || !params || !sim) return false;

    int bloques_necesarios = (sim->tamano_kb + params->tamano_bloque_kb - 1) / params->tamano_bloque_kb;
    if (bloques_necesarios <= 0) bloques_necesarios = 1;

    Archivo arch;
    sim_a_archivo(sim, &arch);
    arch.bloque_indice = -1;
    arch.cantidad_bloques = 0;
    arch.bloques_datos = NULL;

    bool ok = false;
    switch (params->mecanismo) {
        case MEC_CONTIGUA:
            ok = asignar_contigua(disco, &arch, bloques_necesarios);
            if (!ok && posible_frag_externa && contar_bloques_libres(disco) >= bloques_necesarios) {
                *posible_frag_externa = true;
            }
            break;
        case MEC_ENLAZADA:
            ok = asignar_enlazada(disco, &arch, bloques_necesarios);
            break;
        case MEC_INDEXADA:
            ok = asignar_indexada(disco, &arch, bloques_necesarios);
            break;
        default:
            ok = false;
            break;
    }

    if (ok) {
        archivo_a_sim(&arch, sim);
        sim->asignado = true;
        sim->activo = true;
    } else {
        free(arch.bloques_datos);
    }

    return ok;
}

static int simular_acceso_archivo(Disco *disco, const ParametrosSimulacion *params,
                                  ArchivoSimulado *sim, int bloque_logico, int *accesos_out) {
    if (accesos_out) *accesos_out = 0;
    if (!disco || !params || !sim || !sim->asignado || sim->cantidad_bloques <= 0) {
        return -1;
    }

    int idx = bloque_logico % sim->cantidad_bloques;
    if (idx < 0) idx += sim->cantidad_bloques;

    Archivo arch;
    sim_a_archivo(sim, &arch);

    int bloque_fisico = -1;
    int accesos_necesarios = 0;

    switch (params->mecanismo) {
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

    if (bloque_fisico >= 0) {
        if (accesos_necesarios <= 0) accesos_necesarios = 1;
        if (accesos_out) *accesos_out = accesos_necesarios;
        sim->accesos_realizados++;
    }

    return bloque_fisico;
}

static void procesar_eliminacion_periodica(Disco *disco, EstadoSimulacion *estado,
                                           ArchivoSimulado *archivos, int cantidad_archivos) {
    if (!disco || !estado || !archivos || cantidad_archivos <= 0) return;

    int indices_activos[512];
    int n_activos = 0;
    for (int i = 0; i < cantidad_archivos && n_activos < 512; i++) {
        if (archivos[i].activo && archivos[i].asignado) {
            indices_activos[n_activos++] = i;
        }
    }

    if (n_activos == 0) return;

    int elegido = indices_activos[rand() % n_activos];
    liberar_archivo_simulado(disco, &archivos[elegido]);
    estado->eventos_eliminacion++;
}

static bool procesar_creacion_periodica(Disco *disco, const ParametrosSimulacion *params,
                                         EstadoSimulacion *estado, ArchivoSimulado *archivos,
                                         int *cantidad_archivos, int capacidad_archivos, int tiempo) {
    if (!disco || !params || !estado || !archivos || !cantidad_archivos) return true;
    if (*cantidad_archivos >= capacidad_archivos) return false;

    int idx = *cantidad_archivos;
    int rango = params->tam_max_archivo_kb - params->tam_min_archivo_kb + 1;
    int tam_kb = params->tam_min_archivo_kb + ((rango > 0) ? (rand() % rango) : 0);

    memset(&archivos[idx], 0, sizeof(ArchivoSimulado));
    archivos[idx].id = idx + 1;
    snprintf(archivos[idx].nombre, sizeof(archivos[idx].nombre), "archivo_%d.dat", archivos[idx].id);
    archivos[idx].tamano_kb = tam_kb;
    archivos[idx].tiempo_llegada = tiempo;
    archivos[idx].bloque_indice = -1;
    archivos[idx].cantidad_bloques = 0;
    archivos[idx].bloques_datos = NULL;
    archivos[idx].accesos_realizados = 0;

    bool frag_externa = false;
    if (intentar_asignar_archivo(disco, params, &archivos[idx], &frag_externa)) {
        estado->eventos_creacion++;
        (*cantidad_archivos)++;
        return true;
    }

    estado->fallos_asignacion++;
    if (frag_externa && params->mecanismo == MEC_CONTIGUA) {
        estado->detenida_por_fragmentacion = true;
        printf("[t=%ds] Simulacion detenida por fragmentacion externa al intentar asignar '%s' (%d KB).\n",
               tiempo, archivos[idx].nombre, archivos[idx].tamano_kb);
    } else {
        printf("[t=%ds] Simulacion detenida por espacio insuficiente al intentar asignar '%s' (%d KB).\n",
               tiempo, archivos[idx].nombre, archivos[idx].tamano_kb);
    }
    return false;
}

static void procesar_acceso_periodico(Disco *disco, const ParametrosSimulacion *params,
                                      EstadoSimulacion *estado, ArchivoSimulado *archivos,
                                      int cantidad_archivos, int tiempo) {
    if (!disco || !params || !estado || !archivos || cantidad_archivos <= 0) return;

    int indices_activos[512];
    int n_activos = 0;
    for (int i = 0; i < cantidad_archivos && n_activos < 512; i++) {
        if (archivos[i].activo && archivos[i].asignado && archivos[i].cantidad_bloques > 0) {
            indices_activos[n_activos++] = i;
        }
    }

    if (n_activos == 0) return;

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

bool ejecutar_simulacion(Disco *disco, const ParametrosSimulacion *params, EstadoSimulacion *estado) {
    if (!disco || !params || !estado) return false;

    const int CAPACIDAD_ARCHIVOS = 512;
    ArchivoSimulado *archivos = calloc((size_t)CAPACIDAD_ARCHIVOS, sizeof(ArchivoSimulado));
    if (!archivos) return false;

    int cantidad_archivos = 0;
    bool detener_simulacion = false;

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

    free(archivos);
    return true;
}