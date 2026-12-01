#include <stdio.h>
#include <stdlib.h>
#include "indexada.h"

// Función para asignar bloques en el disco para un archivo indexado específico
bool asignar_indexada(Disco *disco, Archivo *archivo, int cantidad_bloques) { // Asigna bloques en el disco para un archivo indexado específico
    if (!disco || !archivo || !disco->bloques || disco->total_bloques <= 0) return false; // Verifica si los punteros y la estructura del disco son válidos

    int bloques_datos_necesarios = cantidad_bloques; // Toma la cantidad de bloques de datos solicitada desde la simulación
    if (bloques_datos_necesarios <= 0) { // Si no se entregó cantidad de bloques, la calcula desde el tamaño en KB y el tamaño de bloque del disco
        bloques_datos_necesarios = calcular_bloques(archivo->tamano_kb, disco->tamano_bloque_kb);
    }
    if (bloques_datos_necesarios <= 0) return false; // Verifica si el número de bloques de datos necesarios es válido

    int total_necesarios = bloques_datos_necesarios + 1; // Total de bloques necesarios (bloques de datos + 1 bloque de índice)
    if (total_necesarios > disco->total_bloques) return false; // Verifica si el total requerido cabe en el disco

    int libres = 0; // Contador de bloques libres en el disco
    for (int i = 0; i < disco->total_bloques; i++) { // Itera sobre todos los bloques del disco
        if (!disco->bloques[i].ocupado) libres++; // Incrementa el contador si el bloque actual está libre
    }
    if (libres < total_necesarios) return false; // Verifica si hay suficientes bloques libres en el disco para asignar al archivo

    int pos_indice = -1; // Variable para almacenar la posición del bloque de índice
    for (int i = 0; i < disco->total_bloques; i++) { // Itera sobre todos los bloques del disco para encontrar un bloque libre para el índice
        if (!disco->bloques[i].ocupado) { // Verifica si el bloque actual está libre
            pos_indice = i; // Guarda la posición del bloque libre para el índice
            break; // Sale del bucle después de encontrar el primer bloque libre
        }
    }
    if (pos_indice < 0) return false; // Verifica que se haya encontrado un bloque disponible para el índice

    int *indices_temp = (int*) malloc((size_t)bloques_datos_necesarios * sizeof(int)); // Reserva memoria para un arreglo temporal de índices de bloques de datos
    if (!indices_temp) return false; // Verifica si la memoria fue asignada correctamente

    int encontrados = 0; // Contador de bloques de datos encontrados
    for (int i = 0; i < disco->total_bloques && encontrados < bloques_datos_necesarios; i++) { // Itera sobre todos los bloques del disco para encontrar bloques libres para los datos
        if (i != pos_indice && !disco->bloques[i].ocupado) { // Verifica si el bloque actual está libre y no es el bloque de índice
            indices_temp[encontrados] = i; // Guarda la posición del bloque libre en el arreglo temporal de índices
            encontrados++; // Incrementa el contador de bloques de datos encontrados
        }
    }

    if (encontrados < bloques_datos_necesarios) { // Si no se encontraron suficientes bloques de datos libres, libera la memoria temporal y retorna false
        free(indices_temp); // Libera la memoria temporal asignada para los índices de bloques de datos
        return false; // Retorna false indicando que no se pudieron asignar suficientes bloques de datos
    }

    int *bloques_archivo = (int*) malloc((size_t)bloques_datos_necesarios * sizeof(int)); // Reserva memoria temporal para el arreglo de bloques de datos del archivo
    if (!bloques_archivo) { // Verifica si la memoria para los bloques de datos del archivo fue asignada correctamente
        free(indices_temp); // Libera el arreglo temporal si falla la asignación final
        return false; // Retorna false indicando que no se pudo asignar memoria para el archivo
    }

    if (!reservar_bloque(disco, pos_indice, archivo->nombre)) { // Reserva el bloque de índice en el disco para el archivo
        free(bloques_archivo); // Libera el arreglo del archivo si falla la reserva del índice
        free(indices_temp); // Libera el arreglo temporal de índices
        return false; // Retorna false si no se pudo reservar el bloque de índice
    }

    for (int i = 0; i < bloques_datos_necesarios; i++) { // Itera sobre los bloques de datos encontrados y los reserva en el disco
        if (!reservar_bloque(disco, indices_temp[i], archivo->nombre)) { // Reserva cada bloque de datos; si falla, revierte lo reservado
            for (int j = 0; j < i; j++) {
                liberar_bloque(disco, indices_temp[j]);
            }
            liberar_bloque(disco, pos_indice);
            free(bloques_archivo);
            free(indices_temp);
            return false;
        }
        bloques_archivo[i] = indices_temp[i]; // Guarda la posición física del bloque de datos reservado en el arreglo del archivo
    }

    disco->bloques[pos_indice].indices = indices_temp; // Asigna el arreglo temporal de índices al bloque de índice en el disco
    disco->bloques[pos_indice].num_indices = bloques_datos_necesarios; // Asigna el número de índices al bloque de índice en el disco
    archivo->bloques_datos = bloques_archivo; // Asigna el arreglo de bloques de datos al archivo
    archivo->bloque_indice = pos_indice; // Asigna la posición del bloque de índice al archivo
    archivo->cantidad_bloques = bloques_datos_necesarios; // Asigna la cantidad de bloques de datos al archivo

    return true; // Retorna true indicando que la asignación fue exitosa
}

// Función para acceder a un bloque específico de un archivo indexado en el disco
int acceder_indexada(Disco *disco, Archivo *archivo, int posicion_logica, int tamano_bloque_kb, int *accesos_necesarios) { // Accede a un bloque específico de un archivo indexado en el disco
    (void)tamano_bloque_kb; // La posición lógica ya viene expresada como índice de bloque lógico

    if (!disco || !disco->bloques || disco->total_bloques <= 0 || !archivo || archivo->cantidad_bloques <= 0) { // Verifica si los punteros, el disco y el archivo son válidos
        if (accesos_necesarios) *accesos_necesarios = 0; // Si el puntero de accesos_necesarios no es NULL, establece el valor a 0
        return -1; // Retorna -1 si los parámetros no son válidos
    }

    int indice_bloque_logico = posicion_logica; // Usa directamente el índice del bloque lógico solicitado
    if (indice_bloque_logico < 0 || indice_bloque_logico >= archivo->cantidad_bloques) { // Verifica si el índice del bloque lógico está dentro del rango válido de bloques asignados al archivo
        if (accesos_necesarios) *accesos_necesarios = 0; // Si el puntero de accesos_necesarios no es NULL, establece el valor a 0
        return -1; // Retorna -1 indicando que la posición lógica solicitada está fuera del rango válido de bloques asignados al archivo
    }

    int pos_bloque_indice = archivo->bloque_indice; // Obtiene la posición del bloque índice del archivo
    if (pos_bloque_indice < 0 || pos_bloque_indice >= disco->total_bloques) { // Verifica si la posición del bloque índice está dentro del rango válido de bloques del disco
        if (accesos_necesarios) *accesos_necesarios = 0; // Si el puntero de accesos_necesarios no es NULL, establece el valor a 0
        return -1; // Retorna -1 indicando que la posición del bloque índice está fuera del rango válido de bloques del disco
    }

    Bloque *bloque_idx = &disco->bloques[pos_bloque_indice]; // Obtiene el puntero al bloque índice del disco
    if (!bloque_idx->indices || indice_bloque_logico >= bloque_idx->num_indices) { // Verifica que el arreglo de índices exista y contenga el bloque solicitado
        if (accesos_necesarios) *accesos_necesarios = 0; // Si el puntero de accesos_necesarios no es NULL, establece el valor a 0
        return -1; // Retorna -1 si no existe el índice para el bloque lógico solicitado
    }

    if (accesos_necesarios) { // Si el puntero de accesos_necesarios no es NULL, establece el valor a 2 (1 acceso al bloque índice y 1 acceso al bloque de datos)
        *accesos_necesarios = 2; // 1 acceso al bloque índice y 1 acceso al bloque de datos
    }

    return bloque_idx->indices[indice_bloque_logico]; // Retorna la posición física del bloque de datos correspondiente al índice del bloque lógico solicitado
}