CC = gcc
CFLAGS = -Wall -Wextra -std=c17 -lpthread
TARGET = simulador

all: $(TARGET)

$(TARGET): main.c disco.c disco.h
	$(CC) $(CFLAGS) -o $(TARGET) main.c disco.c

clean:
	rm -f $(TARGET)

.PHONY: all clean