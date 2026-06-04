/**
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 10: p2_client
 * Programul consta intr-un client TCP care se conecteaza la serverul de la problema 2, trimite comenzi si afiseaza raspunsurile.
 */

#include <arpa/inet.h>   // inet_pton() si htons() pentru conversia IP-ului si portului.
#include <netinet/in.h>  // struct sockaddr_in pentru adresa IPv4 a serverului.
#include <stdint.h>      // uint16_t pentru conversia portului.
#include <stdio.h>       // printf(), fprintf(), perror(), fgets() si stdin.
#include <stdlib.h>      // EXIT_SUCCESS, EXIT_FAILURE si atoi().
#include <string.h>      // strlen(), memset() si strncmp().
#include <sys/socket.h>  // socket(), connect(), send() si recv().
#include <unistd.h>      // close().

#define DEFAULT_PORT 8080  // Portul implicit pe care asculta serverul de la problema 2.
#define BUFFER_SIZE 1024   // Marimea bufferului pentru citire si trimitere de mesaje.

// main se conecteaza la serverul TCP, citeste comenzi de la tastatura si afiseaza raspunsuri.
int main(int argc, char **argv)
{
    // ip este adresa serverului; implicit clientul se conecteaza local.
    const char *ip = argc >= 2 ? argv[1] : "127.0.0.1";
    // port este citit din argv[2] sau foloseste DEFAULT_PORT.
    int port = argc >= 3 ? atoi(argv[2]) : DEFAULT_PORT;

    // fd este socket-ul TCP folosit pentru conexiunea la server.
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == -1) {
        perror("socket");
        return EXIT_FAILURE;
    }

    // server_addr pastreaza adresa IPv4 si portul serverului.
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons((uint16_t)port);

    if (inet_pton(AF_INET, ip, &server_addr.sin_addr) != 1) {
        fprintf(stderr, "Adresa IP invalida.\n");
        close(fd);
        return EXIT_FAILURE;
    }

    if (connect(fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1) {
        perror("connect");
        close(fd);
        return EXIT_FAILURE;
    }

    // buffer este refolosit pentru mesajul de salut, inputul utilizatorului si raspunsurile serverului.
    char buffer[BUFFER_SIZE];
    ssize_t bytes = recv(fd, buffer, sizeof(buffer) - 1, 0);
    if (bytes > 0) {
        buffer[bytes] = '\0';
        printf("%s", buffer);
    }

    while (fgets(buffer, sizeof(buffer), stdin) != NULL) {
        send(fd, buffer, strlen(buffer), 0);

        bytes = recv(fd, buffer, sizeof(buffer) - 1, 0);
        if (bytes <= 0) {
            break;
        }

        buffer[bytes] = '\0';
        printf("%s", buffer);

        if (strncmp(buffer, "Conexiune inchisa", 17) == 0) {
            break;
        }
    }

    close(fd);
    return EXIT_SUCCESS;
}
/*
gcc -Wall -Wextra -Wpedantic -g -std=c11 -D_XOPEN_SOURCE=700 -pthread -lrt -o p2_client p2_client.c

./p2_client 127.0.0.1 8080
Server Tema 10. Comenzi: UPPER, LOWER, REVERSE, COUNT, STATS, QUIT
UPPER salut
UPPER rezultat: SALUT
LOWER JOS
LOWER rezultat: jos
REVERSE abcd
REVERSE rezultat: dcba
COUNT ana are mere
COUNT rezultat: 12 caractere
STATS ana are pere
STATS rezultat: litere=10, cifre=0, spatii=2
QUIT
Conexiune inchisa.

./p2_client 127.0.0.1 8080
Server Tema 10. Comenzi: UPPER, LOWER, REVERSE, COUNT, STATS, QUIT
REVERSE fasf
REVERSE rezultat: fsaf
QUIT
Conexiune inchisa.

./p2_client 127.0.0.1 8080
Server Tema 10. Comenzi: UPPER, LOWER, REVERSE, COUNT, STATS, QUIT
UPPER mic
UPPER rezultat: MIC
QUIT
Conexiune inchisa.

clang-tidy p2_client.c -- -Wall -Wextra -Wpedantic -g -std=c11 -D_XOPEN_SOURCE=700 -pthread -lrt
1 warning generated.
Suppressed 1 warnings (1 with check filters).

valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./p2_client
==17558== Memcheck, a memory error detector
==17558== Copyright (C) 2002-2022, and GNU GPL'd, by Julian Seward et al.
==17558== Using Valgrind-3.22.0 and LibVEX; rerun with -h for copyright info
==17558== Command: ./p2_client
==17558==
connect: Connection refused
==17558==
==17558== HEAP SUMMARY:
==17558==     in use at exit: 0 bytes in 0 blocks
==17558==   total heap usage: 2 allocs, 2 frees, 1,496 bytes allocated
==17558==
==17558== All heap blocks were freed -- no leaks are possible
==17558==
==17558== For lists of detected and suppressed errors, rerun with: -s
==17558== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)

valgrind --tool=helgrind ./p2_client
==17563== Helgrind, a thread error detector
==17563== Copyright (C) 2007-2017, and GNU GPL'd, by OpenWorks LLP et al.
==17563== Using Valgrind-3.22.0 and LibVEX; rerun with -h for copyright info
==17563== Command: ./p2_client
==17563==
connect: Connection refused
==17563==
==17563== Use --history-level=approx or =none to gain increased speed, at
==17563== the cost of reduced accuracy of conflicting-access information
==17563== For lists of detected and suppressed errors, rerun with: -s
==17563== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
*/