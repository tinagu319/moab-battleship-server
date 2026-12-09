CC = gcc
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wpedantic

.PHONY: all clean test
all: server

%.o: %.c game.h board.h player.h message.h
	$(CC) $(CFLAGS) -c $<
server: main.o game.o board.o player.o message.o
	$(CC) $(CFLAGS) -o $@ $^

clean:
	rm -f server main.o game.o board.o player.o message.o tests/test_io

test: server
	python3 tests/test_server.py ./server
	$(CC) $(CFLAGS) -I. tests/test_io.c game.c board.c player.c message.c -o tests/test_io
	./tests/test_io
