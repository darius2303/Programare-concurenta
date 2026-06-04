/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 6: server2.c
 * Programul este un server pe UNIX socket care accepta cate un singur client pe rand.
 */

#include <stdio.h> // printf, perror
#include <stdlib.h> // exit, EXIT_FAILURE, EXIT_SUCCESS
#include <string.h> // strlen, strcmp, strncpy, memset
#include <unistd.h> // read, write, close, unlink
#include <sys/socket.h> // socket, bind, listen, accept
#include <sys/un.h> // struct sockaddr_un
#include <time.h> // time

#include "helpers.h" // BUFFER_SIZE, UNIX_SOCKET_PATH, process_request

// functie care se ocupa de comunicarea cu un client conectat
void handle_client(int client_socket_fd, time_t server_start_time)
{
    char request_buffer[BUFFER_SIZE]; // buffer pentru comanda primita de la client
    char response_buffer[BUFFER_SIZE]; // buffer pentru raspunsul care va fi trimis inapoi la client
    // bucla de comunicare cu clientul
    while (1) {
        memset(request_buffer, 0, sizeof(request_buffer)); // curatam bufferul de cerere pentru a putea stoca noua cerere primita de la client
        memset(response_buffer, 0, sizeof(response_buffer)); // curatam bufferul de raspuns pentru a putea stoca noul raspuns

        // citim ce a trimis clientul conectat
        ssize_t bytes_read = read(client_socket_fd, request_buffer, sizeof(request_buffer) - 1);
        // daca bytes_read este 0, inseamna ca clientul a inchis conexiunea, deci afisam mesaj si iesim din bucla
        if (bytes_read == 0) {
            printf("Clientul a inchis conexiunea.\n");
            break;
        }
        // daca a fost o eroare la citire, afisam mesaj de eroare si iesim din bucla
        if (bytes_read < 0) {
            perror("read");
            break;
        }

        request_buffer[bytes_read] = '\0'; // adaugam terminator de string la finalul comenzii primite de la client

        // scoatem newline-ul daca exista
        size_t req_len = strlen(request_buffer); // lungimea comenzii primite de la client
        if (req_len > 0 && request_buffer[req_len - 1] == '\n') {
            request_buffer[req_len - 1] = '\0';
        }
        // afisam comanda primita de la client
        printf("Comanda primita: %s\n", request_buffer);

        // construim raspunsul in functie de cerere
        process_request(request_buffer,response_buffer, sizeof(response_buffer), server_start_time);

        // trimitem raspunsul la client
        ssize_t bytes_written = write(client_socket_fd, response_buffer, strlen(response_buffer) + 1);
        // verificam daca raspunsul a fost trimis cu succes
        if (bytes_written < 0) {
            perror("write");
            break;
        }
        // daca comanda a fost quit, iesim din bucla si inchidem conexiunea cu clientul
        if (strcmp(request_buffer, "quit") == 0) {
            break;
        }
    }
}

int main()
{
    // retinem timpul de start al serverului pentru a putea calcula uptime-ul cand ni se cere
    time_t server_start_time = time(NULL);

    // stergem socketul ramas de la o rulare anterioara
    unlink(UNIX_SOCKET_PATH);

    // cream socketul serverului
    int server_socket_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    // verificam daca socketul a fost creat cu succes
    if (server_socket_fd < 0) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    struct sockaddr_un server_address; // structura pentru adresa serverului pe UNIX socket
    memset(&server_address, 0, sizeof(server_address)); // initializam cu 0 structura de adresa
    server_address.sun_family = AF_UNIX; // familia de adrese (UNIX)
    strncpy(server_address.sun_path, UNIX_SOCKET_PATH, sizeof(server_address.sun_path) - 1); // setam path-ul socketului UNIX al serverului

    // asociem socketul cu adresa specificata
    if (bind(server_socket_fd, (struct sockaddr *)&server_address, sizeof(server_address)) < 0) {
        perror("bind");
        close(server_socket_fd);
        exit(EXIT_FAILURE);
    }

    // backlog 1 pentru ca vrem un singur client simultan
    // listen returneaza eroare daca incercam sa acceptam al doilea client in timp ce primul este conectat
    if (listen(server_socket_fd, 1) < 0) {
        perror("listen");
        close(server_socket_fd);
        unlink(UNIX_SOCKET_PATH);
        exit(EXIT_FAILURE);
    }
    // afisam informatii despre server
    printf("Server UNIX pornit la %s\n", UNIX_SOCKET_PATH);
    printf("Accepta un singur client pe rand.\n\n");
    // bucla principala de acceptare a clientilor
    while (1) {
        // acceptam un client nou
        int client_socket_fd = accept(server_socket_fd, NULL, NULL);
        // verificam daca acceptarea clientului a fost cu succes
        if (client_socket_fd < 0) {
            perror("accept");
            continue;
        }

        printf("Client conectat.\n");
        // dupa ce am acceptat clientul, ne ocupam de comunicarea cu el in functie de comenzile pe care le trimite
        handle_client(client_socket_fd, server_start_time);

        close(client_socket_fd); // inchidem conexiunea cu clientul dupa ce am terminat de comunicat cu el
        printf("Client deconectat. Se asteapta urmatorul client...\n\n");
    }

    close(server_socket_fd); // inchidem socketul serverului inainte de iesire
    unlink(UNIX_SOCKET_PATH); // stergem socketul UNIX creat de server inainte de iesire
    return EXIT_SUCCESS;
}
/*
gcc server2.c -o server2

clang-tidy server2.c -- -std=c17
3 warnings generated.
Suppressed 3 warnings (3 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well.

./server2
Server UNIX pornit la /tmp/pcd_socket
Accepta un singur client pe rand.

Client conectat.
Comanda primita: uptime
 ::: Trimit uptime catre client...
Comanda primita: stats
 ::: Trimit stats catre client...
Comanda primita: cmd:ls
 ::: Trimit output-ul comenzii catre client...
Comanda primita: cmd:tree .
 ::: Trimit output-ul comenzii catre client...
Comanda primita: quit
 ::: Clientul a cerut inchiderea conexiunii.
Client deconectat. Se asteapta urmatorul client...

^C
*/