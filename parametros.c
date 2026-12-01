#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include "parametros.h"

// Función para obtener el nombre del mecanismo de asignación
const char* nombre_mecanismo(MecanismoAsignacion mec) {
    switch (mec) {
        case MEC_CONTIGUA: // Devuelve el nombre del mecanismo de asignación contigua
            return "contigua";
        case MEC_ENLAZADA: // Devuelve el nombre del mecanismo de asignación enlazada
            return "enlazada";
        case MEC_INDEXADA: // Devuelve el nombre del mecanismo de asignación indexada
            return "indexada";
        default: // Devuelve "desconocido" si el mecanismo no es válido
            return "desconocido";
    }
}

// Función para eliminar espacios iniciales y finales de una cadena en su lugar
static void recortar_espacios(char *str) {
    if (!str) return; // Evita trabajar sobre puntero nulo

    size_t inicio = 0; // Índice del primer carácter no espacio
    while (str[inicio] != '\0' && isspace((unsigned char)str[inicio])) {
        inicio++; // Avanza mientras haya espacios iniciales
    }

    if (inicio > 0) { // Desplaza la cadena hacia el inicio si había espacios previos
        memmove(str, str + inicio, strlen(str + inicio) + 1);
    }

    size_t len = strlen(str); // Longitud actual de la cadena ya sin espacios iniciales
    while (len > 0 && isspace((unsigned char)str[len - 1])) {
        str[len - 1] = '\0'; // Elimina espacios finales
        len--;
    }
}

// Función para leer un entero positivo desde la entrada estándar
static bool leer_entero_positivo(const char *prompt, int *valor) {
    char buffer[128]; // Buffer para almacenar la entrada del usuario

    if (!prompt || !valor) return false; // Verifica que los punteros no sean nulos

    printf("%s", prompt); // Muestra el mensaje de solicitud al usuario
    fflush(stdout); // Asegura que el prompt se imprima antes de esperar entrada
    if (!fgets(buffer, sizeof(buffer), stdin)) { // Lee la línea desde entrada estándar
        return false;
    }

    buffer[strcspn(buffer, "\r\n")] = '\0'; // Elimina salto de línea final si existe
    recortar_espacios(buffer); // Limpia espacios sobrantes alrededor del número

    if (buffer[0] == '\0') { // Rechaza cadenas vacías
        return false;
    }

    char *fin = NULL; // Puntero para verificar el final de la conversión
    long num = strtol(buffer, &fin, 10); // Convierte la cadena a un número entero largo

    if (fin == buffer || *fin != '\0') { // Verifica que toda la cadena sea un entero válido sin caracteres extra
        return false;
    }

    if (num <= 0 || num > INT_MAX) { // Verifica que el número sea positivo y quepa en int
        return false;
    }

    *valor = (int)num; // Asigna el valor convertido al puntero proporcionado
    return true;
}

// Función para leer el mecanismo de asignación desde la entrada estándar
static bool leer_mecanismo(MecanismoAsignacion *mec) {
    char buffer[64]; // Buffer para almacenar la entrada del usuario

    if (!mec) return false; // Verifica que el puntero no sea nulo

    while (true) { // Bucle hasta que se obtenga un mecanismo válido
        printf("Mecanismo de asignacion (contigua / enlazada / indexada): "); // Solicita el mecanismo de asignación
        fflush(stdout); // Asegura que el mensaje aparezca en consola antes de leer
        if (!fgets(buffer, sizeof(buffer), stdin)) { // Lee la entrada del usuario
            return false;
        }

        buffer[strcspn(buffer, "\r\n")] = '\0'; // Elimina salto de línea final si existe
        recortar_espacios(buffer); // Elimina espacios iniciales o finales

        for (size_t i = 0; buffer[i] != '\0'; i++) { // Normaliza a minúsculas para aceptar mayúsculas o mixtas
            buffer[i] = (char)tolower((unsigned char)buffer[i]); // Convierte cada carácter a minúscula
        }

        if (strcmp(buffer, "contigua") == 0) { // Selecciona asignación contigua
            *mec = MEC_CONTIGUA;
            return true;
        }
        if (strcmp(buffer, "enlazada") == 0) { // Selecciona asignación enlazada
            *mec = MEC_ENLAZADA;
            return true;
        }
        if (strcmp(buffer, "indexada") == 0) { // Selecciona asignación indexada
            *mec = MEC_INDEXADA;
            return true;
        }

        printf("Mecanismo invalido. Debe ser contigua, enlazada o indexada.\n"); // Informa el error de entrada
    }
}

// Función para leer y validar el rango de tamaños de archivo en KB
static bool leer_rango_archivos(int total_bloques, int tamano_bloque_kb, int *tam_min, int *tam_max) {
    long max_util_kb = (long)total_bloques * (long)tamano_bloque_kb; // Calcula la capacidad total en KB en rango seguro

    if (!tam_min || !tam_max || max_util_kb <= 0) { // Verifica punteros y capacidad válida
        return false;
    }

    while (true) { // Repite hasta que el rango mínimo y máximo sea válido
        int min_tmp = 0; // Almacena temporalmente el tamaño mínimo ingresado
        int max_tmp = 0; // Almacena temporalmente el tamaño máximo ingresado

        while (!leer_entero_positivo("Tamano minimo de archivo (KB): ", &min_tmp)) { // Pide tamaño mínimo válido
            printf("Entrada invalida. Ingrese un entero positivo en KB.\n");
        }

        while (!leer_entero_positivo("Tamano maximo de archivo (KB): ", &max_tmp)) { // Pide tamaño máximo válido
            printf("Entrada invalida. Ingrese un entero positivo en KB.\n");
        }

        if (min_tmp > max_tmp) { // Verifica que el mínimo no exceda al máximo
            printf("El tamano minimo (%d KB) no puede ser mayor que el maximo (%d KB).\n", min_tmp, max_tmp);
            continue;
        }

        if ((long)max_tmp > max_util_kb) { // Verifica que el máximo no supere la capacidad útil del disco
            printf("El tamano maximo (%d KB) supera la capacidad total del disco (%ld KB).\n", max_tmp, max_util_kb);
            continue;
        }

        *tam_min = min_tmp; // Guarda el tamaño mínimo validado
        *tam_max = max_tmp; // Guarda el tamaño máximo validado
        return true;
    }
}

// Función principal para leer y validar todos los parámetros de simulación
bool leer_y_validar_parametros(ParametrosSimulacion *params) {
    if (!params) { // Verifica que el puntero de destino no sea nulo
        return false;
    }

    printf("\n============================================================\n"); // Encabezado ordenado de configuración
    printf("              CONFIGURACION DE LA SIMULACION\n");
    printf("============================================================\n");

    int disco_mb = 0; // Tamaño del disco en MB ingresado por el usuario
    int bloque_kb = 0; // Tamaño del bloque en KB ingresado por el usuario

    while (!leer_entero_positivo("Tamano del disco (MB): ", &disco_mb)) { // Solicita y valida tamaño del disco en MB
        printf("Entrada invalida. Ingrese un entero positivo en MB.\n");
    }

    while (!leer_entero_positivo("Tamano de bloque (KB): ", &bloque_kb)) { // Solicita y valida tamaño del bloque en KB
        printf("Entrada invalida. Ingrese un entero positivo en KB.\n");
    }

    long total_kb = (long)disco_mb * 1024L; // Convierte MB a KB usando tipo largo
    long bloques_long = total_kb / (long)bloque_kb; // Calcula cantidad de bloques disponibles

    if (bloques_long <= 0 || bloques_long > INT_MAX) { // Verifica que exista al menos 1 bloque y quepa en int
        printf("Configuracion invalida: el tamano de bloque no genera una cantidad valida de bloques.\n");
        return false;
    }

    int total_bloques = (int)bloques_long; // Convierte el total de bloques a entero validado

    MecanismoAsignacion mec; // Mecanismo de asignación elegido por el usuario
    if (!leer_mecanismo(&mec)) { // Lee y valida el mecanismo de asignación
        return false;
    }

    int tam_min = 0; // Tamaño mínimo de archivo validado
    int tam_max = 0; // Tamaño máximo de archivo validado
    if (!leer_rango_archivos(total_bloques, bloque_kb, &tam_min, &tam_max)) { // Lee y valida el rango de archivos
        return false;
    }

    params->tamano_disco_mb = disco_mb; // Asigna tamaño de disco en MB
    params->tamano_bloque_kb = bloque_kb; // Asigna tamaño de bloque en KB
    params->total_bloques = total_bloques; // Asigna total de bloques calculado
    params->mecanismo = mec; // Asigna mecanismo de asignación
    params->tam_min_archivo_kb = tam_min; // Asigna tamaño mínimo de archivo
    params->tam_max_archivo_kb = tam_max; // Asigna tamaño máximo de archivo

    printf("============================================================\n\n"); // Cierre del bloque de configuración
    return true;
}