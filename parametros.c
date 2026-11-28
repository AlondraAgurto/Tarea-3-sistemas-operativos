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

static bool leer_rango_archivos(int total_bloques, int tamano_bloque_kb, int *tam_min, int *tam_max) {
    int max_util_kb = total_bloques * tamano_bloque_kb;

    if (!tam_min || !tam_max || max_util_kb <= 0) {
        return false;
    }

    while (true) {
        int min_tmp = 0;
        int max_tmp = 0;

        while (!leer_entero_positivo("Tamano minimo de archivo (KB): ", &min_tmp)) {
            printf("Entrada invalida. Ingrese un entero positivo en KB.\n");
        }

        while (!leer_entero_positivo("Tamano maximo de archivo (KB): ", &max_tmp)) {
            printf("Entrada invalida. Ingrese un entero positivo en KB.\n");
        }

        if (min_tmp > max_tmp) {
            printf("El tamano minimo (%d KB) no puede ser mayor que el maximo (%d KB).\n", min_tmp, max_tmp);
            continue;
        }

        if (max_tmp > max_util_kb) {
            printf("El tamano maximo (%d KB) supera la capacidad total del disco (%d KB).\n", max_tmp, max_util_kb);
            continue;
        }

        *tam_min = min_tmp;
        *tam_max = max_tmp;
        return true;
    }
}

// Función principal para leer y validar todos los parámetros de simulación
bool leer_y_validar_parametros(ParametrosSimulacion *params) {
    if (!params) { // Verifica que el puntero no sea nulo
        return false;
    }

    // Inicializa variables para almacenar los valores ingresados por el usuario
    int disco_mb = 0;
    int bloque_kb = 0;

    // Solicita al usuario que ingrese el tamaño del disco en MB y valida la entrada
    while (!leer_entero_positivo("Tamano del disco (MB): ", &disco_mb)) {
        printf("Entrada invalida. Ingrese un entero positivo en MB.\n");
    }

    // Solicita al usuario que ingrese el tamaño del bloque en KB y valida la entrada
    while (!leer_entero_positivo("Tamano de bloque (KB): ", &bloque_kb)) {
        printf("Entrada invalida. Ingrese un entero positivo en KB.\n");
    }

    // Calcula el número total de bloques disponibles en el disco
    long total_kb = (long)disco_mb * 1024L;
    int total_bloques = (int)(total_kb / bloque_kb);

    // Verifica que el número total de bloques sea mayor que cero
    if (total_bloques <= 0) {
        printf("Configuracion invalida: el tamano de bloque supera la capacidad del disco.\n");
        return false;
    }

    // Solicita al usuario que ingrese el mecanismo de asignación y valida la entrada
    MecanismoAsignacion mec;
    if (!leer_mecanismo(&mec)) {
        return false;
    }

    // Solicita al usuario que ingrese el rango de tamaños de archivo y valida la entrada
    int tam_min = 0;
    int tam_max = 0;
    if (!leer_rango_archivos(total_bloques, bloque_kb, &tam_min, &tam_max)) {
        return false;
    }

    // Asigna los valores ingresados y calculados a la estructura de parámetros
    params->tamano_disco_mb = disco_mb;
    params->tamano_bloque_kb = bloque_kb;
    params->total_bloques = total_bloques;
    params->mecanismo = mec;
    params->tam_min_archivo_kb = tam_min;
    params->tam_max_archivo_kb = tam_max;

    return true;
}