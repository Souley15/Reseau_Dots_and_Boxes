CC = gcc
CFLAGS = -Wall -Wextra -g

TARGET = jeu_tcp
SRC = src/main_tcp.c src/game.c src/network_tcp.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $@ $^

clean:
	rm -f $(TARGET)

.PHONY: all clean
