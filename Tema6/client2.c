/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 6: client2.c
 * Programul este un client pe UNIX socket care se conecteaza la server2 si trimite comenzi.
 */

#include <stdio.h> // printf, perror, fgets
#include <stdlib.h> // exit, EXIT_FAILURE, EXIT_SUCCESS
#include <string.h> // strlen, strcmp, strncpy, memset
#include <unistd.h> // read, write, close
#include <sys/socket.h> // socket, connect
#include <sys/un.h> // struct sockaddr_un

#include "helpers.h" // BUFFER_SIZE, UNIX_SOCKET_PATH

int main()
{
    // cream socketul clientului
    int client_socket_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    // verificam daca socketul a fost creat cu succes
    if (client_socket_fd < 0) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    // completam adresa serverului local
    struct sockaddr_un server_address;
    memset(&server_address, 0, sizeof(server_address)); // initializam cu 0 structura adresei
    server_address.sun_family = AF_UNIX; // familia de adrese (UNIX)
    strncpy(server_address.sun_path, UNIX_SOCKET_PATH,  sizeof(server_address.sun_path) - 1); // setam path-ul socketului UNIX al serverului

    // ne conectam la serverul UNIX
    if (connect(client_socket_fd, (struct sockaddr *)&server_address, sizeof(server_address)) < 0) {
        perror("connect");
        close(client_socket_fd);
        exit(EXIT_FAILURE);
    }
    // afisam informatii despre conexiune
    printf("Conectat la serverul UNIX: %s\n", UNIX_SOCKET_PATH);
    printf("Comenzi disponibile: uptime | stats | cmd:<comanda> | quit\n\n");

    char input_buffer[BUFFER_SIZE]; // buffer pentru comanda citita de la tastatura
    char response_buffer[BUFFER_SIZE]; // buffer pentru raspunsul primit de la server
    // bucla principala pentru citirea comenzilor si trimiterea la server
    while (1) {
        printf(" >>> "); // prompt pentru comanda

        // citim comanda de la tastatura
        if (fgets(input_buffer, sizeof(input_buffer), stdin) == NULL) {
            printf("\nSe inchide clientul.\n");
            break;
        }

        // scoatem newline-ul de la final, daca exista
        size_t input_len = strlen(input_buffer); // lungimea comenzii citite
        if (input_len > 0 && input_buffer[input_len - 1] == '\n') {
            input_buffer[input_len - 1] = '\0';
        }
        // ignoram comanda daca este goala
        if (strlen(input_buffer) == 0) {
            continue;
        }

        // trimitem comanda catre server prin conexiunea deja facuta
        ssize_t bytes_written = write(client_socket_fd, input_buffer, strlen(input_buffer));
        // verificam daca comanda a fost trimisa cu succes
        if (bytes_written < 0) {
            perror("write");
            break;
        }
        // curatam bufferul de raspuns pentru a putea stoca noul raspuns primit de la server
        memset(response_buffer, 0, sizeof(response_buffer)); 

        // citim raspunsul primit de la server
        ssize_t bytes_read = read(client_socket_fd, response_buffer, sizeof(response_buffer) - 1);
        // verificam daca am primit raspunsul cu succes
        // daca bytes_read este 0, inseamna ca serverul a inchis conexiunea, deci afisam mesaj si iesim din bucla
        if (bytes_read == 0) {
            printf("Serverul a inchis conexiunea.\n");
            break;
        }
        // daca a fost o eroare la citire, afisam mesaj de eroare si iesim din bucla
        if (bytes_read < 0) {
            perror("read");
            break;
        }

        response_buffer[bytes_read] = '\0'; // adaugam terminator de string la finalul raspunsului primit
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
gcc client2.c -o client2

clang-tidy client2.c -- -std=c17
3 warnings generated.
Suppressed 3 warnings (3 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well.

./client2
Conectat la serverul UNIX: /tmp/pcd_socket
Comenzi disponibile: uptime | stats | cmd:<comanda> | quit

 >>> uptime
Server is UP for 0d 00h:00min:56sec

 >>> stats
=== Statistici CPU si procese ===
top - 20:05:19 up  2:28,  1 user,  load average: 0.07, 0.11, 0.09
Tasks:  44 total,   1 running,  43 sleeping,   0 stopped,   0 zombie
%Cpu(s):  1.2 us,  0.0 sy,  0.0 ni, 98.8 id,  0.0 wa,  0.0 hi,  0.0 si,  0.0 st
MiB Mem :   3836.2 total,   2254.2 free,   1376.4 used,    356.8 buff/cache
MiB Swap:   1024.0 total,   1024.0 free,      0.0 used.   2459.8 avail Mem

    PID USER      PR  NI    VIRT    RES    SHR S  %CPU  %MEM     TIME+ COMMAND
  29538 darius    20   0    9288   5248   3200 R  10.0   0.1   0:00.01 top
      1 root      20   0   21996  12640   9184 S   0.0   0.3   0:01.87 systemd
      2 root      20   0    3120   1920   1920 S   0.0   0.0   0:00.04 init-sy+
      6 root      20   0    3120   1792   1792 S   0.0   0.0   0:00.00 init
     42 root      19  -1   50444  15488  14720 S   0.0   0.4   0:00.81 systemd+
     88 root      20   0   25148   6144   4864 S   0.0   0.2   0:00.52 systemd+
    114 systemd+  20   0   21460  12416  10368 S   0.0   0.3   0:00.20 systemd+
    119 systemd+  20   0   91028   7424   6656 S   0.0   0.2   0:00.41 systemd+

=== Memorie (MB) ===
               total        used        free      shared  buff/cache   available
Mem:            3836        1376        2254           3         356        2459
Swap:           1024           0        1024

=== Memorie virtuala / I-O ===
procs -----------memory---------- ---swap-- -----io---- -system-- -------cpu-------
 r  b   swpd   free   buff  cache   si   so    bi    bo   in   cs us sy id wa st gu
 0  0      0 2308260   8100 357308    0    0   177   170  586    0  1  1 98  0  0  0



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