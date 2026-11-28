#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "parametros.h"

// Función para obtener el nombre del mecanismo de asignación
const char* nombre_mecanismo(MecanismoAsignacion mec) {
    switch (mec) {
        case MEC_CONTIGUA: // Devuelve el nombre del mecanismo de asignación
            return "contigua";
        case MEC_ENLAZADA: // Devuelve el nombre del mecanismo de asignación
            return "enlazada";
        case MEC_INDEXADA: // Devuelve el nombre del mecanismo de asignación
            return "indexada";
        default: // Devuelve "desconocido" si el mecanismo no es válido
            return "desconocido";
    }
}

// Función para leer un entero positivo desde la entrada estándar
static bool leer_entero_positivo(const char *prompt, int *valor) {
    char buffer[128]; // Buffer para almacenar la entrada del usuario

    if (!prompt || !valor) return false; // Verifica que los punteros no sean nulos

    printf("%s", prompt); // Muestra el mensaje de solicitud al usuario
    if (!fgets(buffer, sizeof(buffer), stdin)) {
        return false;
    }

    // Elimina salto de línea final si existe
    buffer[strcspn(buffer, "\r\n")] = '\0';

    // Rechaza cadenas vacías o con espacios sueltos no numéricos
    if (buffer[0] == '\0') {
        return false;
    }

    char *fin = NULL; // Puntero para verificar el final de la conversión
    long num = strtol(buffer, &fin, 10); // Convierte la cadena a un número entero largo

    // Verifica que toda la cadena válida sea un número entero sin basura
    if (fin == buffer) {
        return false;
    }
    while (*fin != '\0') { // Verifica que no haya caracteres no numéricos después del número
        if (!isspace((unsigned char)*fin)) {
            return false;
        }
        fin++;
    }

    if (num <= 0) { // Verifica que el número sea positivo
        return false;
    }

    *valor = (int)num; // Asigna el valor convertido al puntero proporcionado
    return true;
}

// Función para leer el mecanismo de asignación desde la entrada estándar
static bool leer_mecanismo(MecanismoAsignacion *mec) {
    char buffer[64]; // Buffer para almacenar la entrada del usuario

    if (!mec) return false; // Verifica que el puntero no sea nulo

    while (true) { // Bucle infinito hasta que se obtenga una entrada válida
        printf("Mecanismo de asignacion (contigua / enlazada / indexada): "); // Solicita al usuario que ingrese el mecanismo de asignación
        if (!fgets(buffer, sizeof(buffer), stdin)) { // Lee la entrada del usuario
            return false;
        }

        buffer[strcspn(buffer, "\r\n")] = '\0'; // Elimina salto de línea final si existe

        // Normaliza a minúsculas para aceptar entradas como "Contigua" o "CONTIGUA"
        for (size_t i = 0; buffer[i] != '\0'; i++) { // Itera sobre cada carácter de la cadena
            buffer[i] = (char)tolower((unsigned char)buffer[i]); // Convierte el carácter a minúscula
        }

        if (strcmp(buffer, "contigua") == 0) { // Compara la entrada con "contigua"
            *mec = MEC_CONTIGUA;
            return true;
        }
        if (strcmp(buffer, "enlazada") == 0) { // Compara la entrada con "enlazada"
            *mec = MEC_ENLAZADA;
            return true;
        }
        if (strcmp(buffer, "indexada") == 0) { // Compara la entrada con "indexada"
            *mec = MEC_INDEXADA;
            return true;
        }

        printf("Mecanismo invalido. Debe ser contigua, enlazada o indexada.\n");
    }
}