CC = gcc
CFLAGS = -std=c17 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror -pthread -D_POSIX_C_SOURCE=200809L

.PHONY: all clean test memcheck clang-tidy

all: app1 app2 app3

app1: app1.c
	$(CC) $(CFLAGS) app1.c -o app1

app2: app2.c
	$(CC) $(CFLAGS) app2.c -o app2

app3: app3.c
	$(CC) $(CFLAGS) app3.c -o app3

test: all
	printf "ana\nare\nmere\n" > input.txt
	./app1 "cat" '<' input.txt
	./app1 "echo ana" '>' output.txt
	cat output.txt
	./app2 -p 5
	./app3 -p 3 -c 2

memcheck: all
	printf "ana\nare\nmere\n" > input.txt
	valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./app1 "cat" '<' input.txt
	valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./app1 "echo ana" '>' output.txt
	valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./app2 -p 3
	valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./app3 -p 2 -c 2
	valgrind --tool=helgrind ./app1 "cat" '<' input.txt
	valgrind --tool=helgrind ./app1 "echo ana" '>' output.txt
	valgrind --tool=helgrind ./app2 -p 3
	valgrind --tool=helgrind ./app3 -p 2 -c 2

clang-tidy: all
	clang-tidy app1.c -- -std=c17 
	clang-tidy app2.c -- -std=c17 
	clang-tidy app3.c -- -std=c17
clean:
	rm -f app1 app2 app3 input.txt output.txt
	rm -f /tmp/pcd_tema7_*.fifo
