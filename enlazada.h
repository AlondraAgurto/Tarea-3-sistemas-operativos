#ifndef ENLAZADA_H
#define ENLAZADA_H

#include "estructuras.h"
#include "disco.h"

// Funciones para la asignación y acceso de archivos enlazados
bool asignar_enlazada(Disco *disco, Archivo *archivo, int tamano_bloque_kb); // Asigna bloques enlazados en el disco para un archivo
int acceder_enlazada(Disco *disco, Archivo *archivo, int posicion_logica, int tamano_bloque_kb, int *accesos_necesarios); // Accede a un bloque lógico siguiendo los punteros enlazados

#endif