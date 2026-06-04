CC=gcc
CFLAGS= -Wall -Wextra -Wpedantic -g -std=c11 -D_POSIX_C_SOURCE=200809L -pthread

all: app1 app2

app1: app1.c
	$(CC) $(CFLAGS) app1.c -o app1

app2: app2.c
	$(CC) $(CFLAGS) app2.c -o app2

run1: app1
	./app1

run2: app2
	./app2

clean:
	rm -f app1 app2
	rm -f /tmp/fifo_p0_p1_tema8 /tmp/fifo_p0_p2_tema8

clang-tidy: all
		clang-tidy app1.c -- $(CFLAGS)
		clang-tidy app2.c -- $(CFLAGS)

memcheck: all
		valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./app1
		valgrind --tool=helgrind ./app1
		valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./app2
		valgrind --tool=helgrind ./app2
		
.PHONY: all run1 run2 clean clang-tidy memcheck
