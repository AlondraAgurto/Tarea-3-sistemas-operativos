#include <stdio.h>
#include <stdlib.h>
#include "contigua.h"

bool asignar_contigua(Disco *disco, Archivo *archivo, int cantidad_bloques) {
    if (!disco || !archivo || !disco->bloques || disco->total_bloques <= 0) return false;

    int bloques_necesarios = cantidad_bloques;
    if (bloques_necesarios <= 0) {
        bloques_necesarios = calcular_bloques(archivo->tamano_kb, disco->tamano_bloque_kb);
    }
    if (bloques_necesarios <= 0 || bloques_necesarios > disco->total_bloques) return false;

    int inicio = -1;
    int consecutivos = 0;

    for (int i = 0; i < disco->total_bloques; i++) {
        if (!disco->bloques[i].ocupado) {
            if (consecutivos == 0) {
                inicio = i;
            }
            consecutivos++;
            if (consecutivos == bloques_necesarios) {
                break;
            }
        } else {
            consecutivos = 0;
            inicio = -1;
        }
    }

    if (inicio < 0 || consecutivos < bloques_necesarios) {
        return false;
    }

    int *bloques_temp = (int*) malloc((size_t)bloques_necesarios * sizeof(int));
    if (!bloques_temp) return false;

    for (int i = 0; i < bloques_necesarios; i++) {
        int pos_fisica = inicio + i;
        if (!reservar_bloque(disco, pos_fisica, archivo->nombre)) {
            for (int j = 0; j < i; j++) {
                liberar_bloque(disco, bloques_temp[j]);
            }
            free(bloques_temp);
            return false;
        }
        bloques_temp[i] = pos_fisica;
    }

    archivo->bloques_datos = bloques_temp;
    archivo->cantidad_bloques = bloques_necesarios;
    archivo->bloque_indice = inicio;

    return true;
}

int acceder_contigua(Archivo *archivo, int posicion_logica, int tamano_bloque_kb, int *accesos_necesarios) {
    (void)tamano_bloque_kb;

    if (accesos_necesarios) *accesos_necesarios = 0;

    if (!archivo || !archivo->bloques_datos || archivo->cantidad_bloques <= 0) {
        return -1;
    }

    if (posicion_logica < 0 || posicion_logica >= archivo->cantidad_bloques) {
        return -1;
    }

    if (accesos_necesarios) {
        *accesos_necesarios = 1;
    }

    return archivo->bloques_datos[posicion_logica];
}