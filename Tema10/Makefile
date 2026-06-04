CC=gcc
CFLAGS=-Wall -Wextra -Wpedantic -g -std=c11 -D_XOPEN_SOURCE=700 -pthread -lrt

all: p1 p1_inet_sender p1_unix_sender p1_fifo_writer p2_server p2_client

p1: p1.c
	$(CC) $(CFLAGS) -o p1 p1.c

p1_inet_sender: p1_inet_sender.c
	$(CC) $(CFLAGS) -o p1_inet_sender p1_inet_sender.c

p1_unix_sender: p1_unix_sender.c
	$(CC) $(CFLAGS) -o p1_unix_sender p1_unix_sender.c

p1_fifo_writer: p1_fifo_writer.c
	$(CC) $(CFLAGS) -o p1_fifo_writer p1_fifo_writer.c

p2_server: p2_server.c
	$(CC) $(CFLAGS) -pthread -o p2_server p2_server.c

p2_client: p2_client.c
	$(CC) $(CFLAGS) -o p2_client p2_client.c

clang-tidy:
	clang-tidy p1.c -- $(CFLAGS)
	clang-tidy p1_inet_sender.c -- $(CFLAGS)
	clang-tidy p1_unix_sender.c -- $(CFLAGS)
	clang-tidy p1_fifo_writer.c -- $(CFLAGS)
	clang-tidy p2_server.c -- $(CFLAGS)
	clang-tidy p2_client.c -- $(CFLAGS)

clean:
	rm -f p1 p1_inet_sender p1_unix_sender p1_fifo_writer p2_server p2_client
	rm -f /tmp/tema10_unix_socket /tmp/tema10_fifo

.PHONY: all clean clang-tidy
