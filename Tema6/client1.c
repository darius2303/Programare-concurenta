/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 6: client1.c
 * Programul este un client UDP care se conecteaza la serverul UDP implementat in server1.c, trimite comenzi citite de la tastatura si afiseaza raspunsurile primite de la server.
 */
#include <stdio.h> // printf, perror, fgets
#include <stdlib.h> // exit, EXIT_FAILURE, EXIT_SUCCESS
#include <string.h> // strlen, strcmp, memset
#include <unistd.h> // close
#include <arpa/inet.h> // inet_pton
#include <netinet/in.h> // struct sockaddr_in, htons
#include <sys/socket.h> // socket, sendto, recvfrom

#include "helpers.h" // BUFFER_SIZE, SERVER_PORT

#define SERVER_IP "127.0.0.1" // IP-ul local pentru a ne conecta la server

int main()
{
    // cream socketul clientului pentru UDP
    int client_socket_fd = socket(AF_INET, SOCK_DGRAM, 0);
    // verificam daca socketul a fost creat cu succes
    if (client_socket_fd < 0) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    // aici tinem adresa serverului la care trimitem comenzile
    struct sockaddr_in server_address;
    memset(&server_address, 0, sizeof(server_address)); // initializam cu 0 structura adresei
    server_address.sin_family = AF_INET; // familia de adrese (IPv4)
    server_address.sin_port = htons(SERVER_PORT); // portul serverului, convertit la formatul de retea

    // transformam IP-ul din format text in format binar
    if (inet_pton(AF_INET, SERVER_IP, &server_address.sin_addr) <= 0) {
        perror("inet_pton");
        close(client_socket_fd);
        exit(EXIT_FAILURE);
    }
    // afisam informatii despre conexiune
    printf("Client UDP pornit. Server: %s:%d\n", SERVER_IP, SERVER_PORT);
    printf("Comenzi disponibile: uptime | stats | cmd:<comanda> | quit\n\n");

    char input_buffer[BUFFER_SIZE]; // buffer pentru comanda citita de la tastatura
    char response_buffer[BUFFER_SIZE]; // buffer pentru raspunsul primit de la server

    struct sockaddr_in from_address; // adresa de la care primim raspunsul (serverul)
    socklen_t from_address_len = sizeof(from_address); // lungimea structurii de adresa
    // bucla principala de citire a comenzilor si trimitere la server
    while (1) {
        printf(" >>> "); // prompt pentru comanda

        // citim comanda de la tastatura
        // daca fgets intoarce NULL, inseamna ca s-a dat EOF (de ex. Ctrl+D), deci iesim din bucla
        if (fgets(input_buffer, sizeof(input_buffer), stdin) == NULL) {
            printf("\nSe inchide clientul.\n");
            break;
        }

        // scoatem \n de la final, daca exista
        size_t input_len = strlen(input_buffer); // lungimea comenzii citite
        if (input_len > 0 && input_buffer[input_len - 1] == '\n') {
            input_buffer[input_len - 1] = '\0';
        }

        // ignoram liniile goale
        if (strlen(input_buffer) == 0) {
            continue;
        }

        // trimitem comanda catre server
        ssize_t bytes_sent = sendto(client_socket_fd, input_buffer, strlen(input_buffer), 0, (struct sockaddr *)&server_address, sizeof(server_address));
        // verificam daca comanda a fost trimisa cu succes
        if (bytes_sent < 0) {
            perror("sendto");
            continue;
        }

        memset(response_buffer, 0, sizeof(response_buffer)); // curatam bufferul de raspuns pentru a putea stoca noul raspuns

        // asteptam raspunsul de la server
        ssize_t bytes_received = recvfrom(client_socket_fd, response_buffer,sizeof(response_buffer) - 1, 0, (struct sockaddr *)&from_address, &from_address_len);
        // verificam daca am primit raspuns cu succes
        if (bytes_received < 0) {
            perror("recvfrom");
            continue;
        }

        response_buffer[bytes_received] = '\0'; // adaugam terminator de string la finalul raspunsului
        printf("%s\n\n", response_buffer); // afisam raspunsul primit de la server
        // daca comanda a fost quit, iesim din bucla si inchidem clientul
        if (strcmp(input_buffer, "quit") == 0) {
            break;
        }
    }

    close(client_socket_fd); // inchidem socketul clientului
    return EXIT_SUCCESS;
}
/*
gcc client1.c -o client1

clang-tidy client1.c -- -std=c17
4 warnings generated.
Suppressed 4 warnings (4 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well.

./client1
Client UDP pornit. Server: 127.0.0.1:8080
Comenzi disponibile: uptime | stats | cmd:<comanda> | quit

 >>> uptime
Server is UP for 0d 00h:00min:19sec

 >>> stats
=== Statistici CPU si procese ===
top - 20:01:05 up  2:23,  1 user,  load average: 0.04, 0.10, 0.09
Tasks:  44 total,   1 running,  43 sleeping,   0 stopped,   0 zombie
%Cpu(s):  7.1 us,  5.9 sy,  0.0 ni, 87.1 id,  0.0 wa,  0.0 hi,  0.0 si,  0.0 st
MiB Mem :   3836.2 total,   2310.5 free,   1321.1 used,    355.8 buff/cache
MiB Swap:   1024.0 total,   1024.0 free,      0.0 used.   2515.1 avail Mem

    PID USER      PR  NI    VIRT    RES    SHR S  %CPU  %MEM     TIME+ COMMAND
   4863 darius    20   0   53.1g 738256  58972 S  10.0  18.8   9:29.34 node
      1 root      20   0   21996  12640   9184 S   0.0   0.3   0:01.85 systemd
      2 root      20   0    3120   1920   1920 S   0.0   0.0   0:00.04 init-sy+
      6 root      20   0    3120   1792   1792 S   0.0   0.0   0:00.00 init
     42 root      19  -1   50444  15488  14720 S   0.0   0.4   0:00.79 systemd+
     88 root      20   0   25148   6144   4864 S   0.0   0.2   0:00.52 systemd+
    114 systemd+  20   0   21460  12416  10368 S   0.0   0.3   0:00.20 systemd+
    119 systemd+  20   0   91028   7424   6656 S   0.0   0.2   0:00.40 systemd+

=== Memorie (MB) ===
               total        used        free      shared  buff/cache   available
Mem:            3836        1320        2310           3         355        2515
Swap:           1024           0        1024

=== Memorie virtuala / I-O ===
procs -----------memory---------- ---swap-- -----io---- -system-- -------cpu-------
 r  b   swpd   free   buff  cache   si   so    bi    bo   in   cs us sy id wa st gu
 0  0      0 2365968   7520 356928    0    0   182   175  582    0  1  1 98  0  0  0



 >>> cmd:ls
client1
client1.c
client2
client2.c
helpers
helpers.h
server1
server1.c
server2
server2.c


 >>> cmd:tree .
.
├── client1
├── client1.c
├── client2
├── client2.c
├── helpers
├── helpers.h
├── server1
├── server1.c
├── server2
└── server2.c

1 directory, 10 files


 >>> quit
Bye!
*/