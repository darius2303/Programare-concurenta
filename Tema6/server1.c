/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 6: server1.c
 * Programul creaza un server UDP care primeste comenzi de la client si trimite raspunsul inapoi
 */

#include <stdio.h> // printf, perror
#include <stdlib.h> // exit, EXIT_FAILURE, EXIT_SUCCESS
#include <string.h> // strlen, strcmp, memset
#include <unistd.h> // close
#include <arpa/inet.h> // inet_ntoa
#include <netinet/in.h> // struct sockaddr_in, htons, ntohs
#include <sys/socket.h> // socket, bind, recvfrom, sendto, setsockopt
#include <time.h> // time

#include "helpers.h" // BUFFER_SIZE, SERVER_PORT, process_request

int main()
{
    // salvam momentul pornirii ca sa putem calcula uptime-ul
    time_t server_start_time = time(NULL);

    // cream socketul UDP al serverului
    int server_socket_fd = socket(AF_INET, SOCK_DGRAM, 0);
    // verificam daca socketul a fost creat cu succes
    if (server_socket_fd < 0) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    // optiunea asta ne lasa sa repornim mai usor serverul pe acelasi port
    int reuse_opt = 1;
    if (setsockopt(server_socket_fd, SOL_SOCKET, SO_REUSEADDR,
                   &reuse_opt, sizeof(reuse_opt)) < 0) {
        perror("setsockopt");
        close(server_socket_fd);
        exit(EXIT_FAILURE);
    }

    struct sockaddr_in server_address; // adresa pe care serverul va asculta
    memset(&server_address, 0, sizeof(server_address)); // initializam cu 0 structura adresei
    server_address.sin_family = AF_INET; // familia de adrese (IPv4)
    server_address.sin_addr.s_addr = INADDR_ANY; // ascultam pe toate interfetele de retea
    server_address.sin_port = htons(SERVER_PORT); // portul pe care serverul va asculta

    // legam socketul de portul pe care asculta serverul
    // daca bind esueaza, inchidem socketul si iesim din program
    if (bind(server_socket_fd, (struct sockaddr *)&server_address, sizeof(server_address)) < 0) {
        perror("bind");
        close(server_socket_fd);
        exit(EXIT_FAILURE);
    }
    // afisam informatii despre server
    printf("Server UDP pornit pe portul %d\n", SERVER_PORT);

    char request_buffer[BUFFER_SIZE]; // buffer pentru comanda primita de la client
    char response_buffer[BUFFER_SIZE]; // buffer pentru raspunsul care va fi trimis inapoi la client
    struct sockaddr_in client_address; // adresa clientului care a trimis cererea
    socklen_t client_address_len = sizeof(client_address); // lungimea structurii de adresa a clientului
    // bucla principala de asteptare a comenzilor de la client
    while (1) {
        memset(request_buffer, 0, sizeof(request_buffer)); // curatam bufferul de cerere pentru a putea stoca noua cerere primita
        memset(response_buffer, 0, sizeof(response_buffer)); // curatam bufferul de raspuns pentru a putea stoca noul raspuns care va fi trimis inapoi la client

        // asteptam o comanda de la client
        ssize_t bytes_received = recvfrom(server_socket_fd, request_buffer,sizeof(request_buffer) - 1, 0, (struct sockaddr *)&client_address, &client_address_len);
        // verificam daca am primit cererea cu succes
        if (bytes_received < 0) {
            perror("recvfrom");
            continue;
        }

        request_buffer[bytes_received] = '\0'; // adaugam terminator de string la finalul cererii primite

        // scoatem newline-ul daca a fost trimis
        size_t req_len = strlen(request_buffer); // lungimea cererii primite
        if (req_len > 0 && request_buffer[req_len - 1] == '\n') {
            request_buffer[req_len - 1] = '\0';
        }
        // afisam informatii despre cererea primita, inclusiv adresa clientului si comanda trimisa
        printf("Cerere de la %s:%d - %s\n", inet_ntoa(client_address.sin_addr), ntohs(client_address.sin_port), request_buffer);

        // procesam comanda si construim raspunsul
        process_request(request_buffer, response_buffer, sizeof(response_buffer), server_start_time);

        // trimitem raspunsul inapoi catre clientul care a trimis cererea
        ssize_t bytes_sent = sendto(server_socket_fd,response_buffer, strlen(response_buffer), 0, (struct sockaddr *)&client_address, client_address_len);
        // verificam daca raspunsul a fost trimis cu succes
        if (bytes_sent < 0) {
            perror("sendto");
        }

        // la UDP serverul ramane pornit si dupa quit
        if (strcmp(request_buffer, "quit") == 0) {
            printf("Clientul a inchis conexiunea, dar serverul ramane activ.\n");
        }
    }

    close(server_socket_fd); // inchidem socketul serverului 
    return EXIT_SUCCESS;
}
/*
gcc server1.c -o server1

clang-tidy server1.c -- -std=c17
4 warnings generated.
Suppressed 4 warnings (4 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well.

./server1
Server UDP pornit pe portul 8080
Cerere de la 127.0.0.1:47294 - uptime
 ::: Trimit uptime catre client...
Cerere de la 127.0.0.1:47294 - stats
 ::: Trimit stats catre client...
Cerere de la 127.0.0.1:47294 - cmd:ls
 ::: Trimit output-ul comenzii catre client...
Cerere de la 127.0.0.1:47294 - cmd:tree .
 ::: Trimit output-ul comenzii catre client...
Cerere de la 127.0.0.1:47294 - quit
 ::: Clientul a cerut inchiderea conexiunii.
Clientul a inchis conexiunea, dar serverul ramane activ.
^C
*/