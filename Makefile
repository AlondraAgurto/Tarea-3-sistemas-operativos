CC      := gcc
CFLAGS  := -std=c17 -Wall -Wextra -g
LDFLAGS := -pthread

TARGET  := simulador_disco
SRCS    := main.c estructuras.c disco.c contigua.c enlazada.c indexada.c parametros.c simulacion.c estadisticas.c
OBJS    := $(SRCS:.c=.o)

.PHONY: all clean rebuild

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)

rebuild: clean all