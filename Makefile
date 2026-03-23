CC      = gcc
CFLAGS  = -Wall -Wextra -std=c11 -O2 -g
LIBS    = -lpthread

all: server client

server: server.c protocol.h
	$(CC) $(CFLAGS) -o server server.c $(LIBS)

client: client.c protocol.h
	$(CC) $(CFLAGS) -o client client.c $(LIBS)

clean:
	rm -f server client

.PHONY: all clean
