CC      := gcc # Compilador C estándar en entorno UNIX/Linux
CFLAGS  := -std=c17 -Wall -Wextra -g # Estándar C17, advertencias estrictas y símbolos de depuración
LDFLAGS := -pthread # Enlace con la librería de hilos POSIX

TARGET  := simulador_disco # Nombre del ejecutable final
SRCS    := main.c estructuras.c disco.c contigua.c enlazada.c indexada.c parametros.c simulacion.c estadisticas.c # Archivos fuente del proyecto
OBJS    := $(SRCS:.c=.o) # Archivos objeto intermedios

.PHONY: all clean rebuild # Reglas que no corresponden a archivos físicos

all: $(TARGET) # Compila y enlaza el binario principal

$(TARGET): $(OBJS) # Enlaza todos los objetos en el ejecutable final
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDFLAGS)

%.o: %.c # Compila cada archivo .c a su respectivo .o
	$(CC) $(CFLAGS) -c $< -o $@

clean: # Elimina archivos objeto y el binario compilado
	rm -f $(OBJS) $(TARGET)

rebuild: clean all # Limpia y recompila todo el proyecto desde cero