#include <stdio.h>
#include <stdlib.h>
#include "enlazada.h"

// Función para asignar bloques de forma enlazada en el disco para un archivo específico
bool asignar_enlazada(Disco *disco, Archivo *archivo, int cantidad_bloques) {
    if (!disco || !archivo || !disco->bloques || disco->total_bloques <= 0) return false; // Verifica que los punteros y la estructura del disco sean válidos

    int bloques_necesarios = cantidad_bloques; // Toma la cantidad de bloques solicitada desde la simulación
    if (bloques_necesarios <= 0) { // Si no se entregó cantidad de bloques, la calcula desde el tamaño en KB y el tamaño de bloque del disco
        bloques_necesarios = calcular_bloques(archivo->tamano_kb, disco->tamano_bloque_kb);
    }
    if (bloques_necesarios <= 0 || bloques_necesarios > disco->total_bloques) return false; // Verifica que la cantidad de bloques sea válida y quepa en el disco

    int libres = calcular_espacio_libre(disco); // Consulta la cantidad de bloques libres disponibles en el disco
    if (libres < bloques_necesarios) return false; // Si no hay suficientes bloques libres, no se puede asignar

    int *bloques_temp = (int*) malloc((size_t)bloques_necesarios * sizeof(int)); // Reserva arreglo temporal para guardar las posiciones físicas asignadas
    if (!bloques_temp) return false; // Verifica que la asignación temporal haya sido exitosa

    int encontrados = 0; // Contador de bloques libres encontrados para el archivo
    for (int i = 0; i < disco->total_bloques && encontrados < bloques_necesarios; i++) { // Recorre el disco buscando bloques libres
        if (!disco->bloques[i].ocupado) { // Si el bloque está libre, lo toma para la cadena
            bloques_temp[encontrados] = i; // Guarda la posición física del bloque
            encontrados++; // Incrementa el contador de bloques encontrados
        }
    }

    if (encontrados < bloques_necesarios) { // Doble chequeo por seguridad si no se alcanzaron los bloques necesarios
        free(bloques_temp); // Libera la memoria temporal
        return false; // Retorna false indicando fallo en la asignación
    }

    int *bloques_definitivos = (int*) malloc((size_t)bloques_necesarios * sizeof(int)); // Reserva el arreglo definitivo de bloques del archivo
    if (!bloques_definitivos) { // Si falla la reserva definitiva, limpia y sale
        free(bloques_temp); // Libera el arreglo temporal
        return false; // Retorna false
    }

    for (int i = 0; i < bloques_necesarios; i++) { // Reserva cada bloque en el disco y enlaza punteros
        int actual = bloques_temp[i]; // Bloque actual en la cadena
        if (!reservar_bloque(disco, actual, archivo->nombre)) { // Marca el bloque como ocupado con el nombre del archivo; si falla, revierte lo reservado
            for (int j = 0; j < i; j++) {
                int previo = bloques_definitivos[j];
                disco->bloques[previo].siguiente = -1;
                liberar_bloque(disco, previo);
            }
            free(bloques_definitivos);
            free(bloques_temp);
            return false;
        }

        if (i < bloques_necesarios - 1) { // Si no es el último bloque, apunta al siguiente bloque de la cadena
            disco->bloques[actual].siguiente = bloques_temp[i + 1]; // Guarda el índice del siguiente bloque
        } else { // Si es el último bloque, marca fin de cadena con -1
            disco->bloques[actual].siguiente = -1; // Fin de la lista enlazada
        }

        bloques_definitivos[i] = actual; // Registra la posición física en el arreglo definitivo
    }

    archivo->bloques_datos = bloques_definitivos; // Asigna el arreglo definitivo al archivo
    archivo->cantidad_bloques = bloques_necesarios; // Guarda el total de bloques asignados al archivo
    archivo->bloque_indice = bloques_definitivos[0]; // Guarda el primer bloque de la cadena como referencia inicial

    free(bloques_temp); // Libera el arreglo temporal ya que todo quedó copiado
    return true; // Asignación enlazada completada con éxito
}

// Función para acceder a un bloque específico de un archivo enlazado siguiendo los enlaces
int acceder_enlazada(Disco *disco, Archivo *archivo, int posicion_logica, int tamano_bloque_kb, int *accesos_necesarios) {
    (void)tamano_bloque_kb; // La posición lógica ya viene expresada como índice de bloque lógico

    if (!disco || !disco->bloques || disco->total_bloques <= 0 || !archivo || archivo->cantidad_bloques <= 0) { // Valida parámetros de entrada y estado del archivo
        if (accesos_necesarios) *accesos_necesarios = 0; // Sin accesos si los parámetros son inválidos
        return -1; // Retorna -1 indicando error de acceso
    }

    if (posicion_logica < 0 || posicion_logica >= archivo->cantidad_bloques) { // Verifica que la posición lógica esté dentro del rango del archivo
        if (accesos_necesarios) *accesos_necesarios = 0; // Sin accesos si está fuera de rango
        return -1; // Retorna -1 por posición lógica fuera de límite
    }

    int bloque_actual = archivo->bloque_indice; // Comienza el recorrido desde el primer bloque enlazado del archivo
    int accesos = 0; // Contador de accesos a bloques realizados durante el recorrido

    for (int paso = 0; paso <= posicion_logica; paso++) { // Avanza enlace por enlace hasta llegar al bloque lógico solicitado
        if (bloque_actual < 0 || bloque_actual >= disco->total_bloques) { // Verifica que el enlace actual esté dentro del disco
            if (accesos_necesarios) *accesos_necesarios = accesos; // Registra los accesos hechos hasta el fallo
            return -1; // Retorna -1 si el enlace es inválido
        }
        accesos++; // Cuenta el acceso a este bloque del disco

        if (paso == posicion_logica) { // Si ya llegamos al bloque lógico buscado, devolvemos su posición física
            if (accesos_necesarios) *accesos_necesarios = accesos; // Guarda la cantidad total de accesos necesarios
            return bloque_actual; // Retorna la dirección física encontrada
        }

        bloque_actual = disco->bloques[bloque_actual].siguiente; // Salta al siguiente bloque siguiendo el puntero enlazado
    }

    if (accesos_necesarios) *accesos_necesarios = accesos; // Actualiza el contador de accesos si no se encontró
    return -1; // Retorna -1 si la cadena terminó antes de tiempo
}