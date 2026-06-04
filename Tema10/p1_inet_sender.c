/**
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 10: p1_inet_sender
 * Programul se conecteaza la serverul TCP INET si trimite un mesaj.
 */

#include <arpa/inet.h>   // inet_pton() si htons() pentru conversia adresei IP si a portului.
#include <netinet/in.h>  // struct sockaddr_in si tipuri INADDR pentru socket-uri IPv4.
#include <stdint.h>      // uint16_t pentru conversia portului.
#include <stdio.h>       // perror() pentru afisarea erorilor de la apeluri de sistem.
#include <stdlib.h>      // EXIT_SUCCESS, EXIT_FAILURE si atoi().
#include <string.h>      // strlen() si memset().
#include <sys/socket.h>  // socket() si connect().
#include <unistd.h>      // write() si close().

#define DEFAULT_PORT 9090  // Portul TCP implicit pe care asculta multiplexer-ul.
#define BUFFER_SIZE 1024   // Marimea generala a bufferului folosit in proiect.

// main se conecteaza la serverul TCP INET si trimite un mesaj.
int main(int argc, char **argv)
{
    // message este textul trimis pe socket-ul INET; poate veni din argv[1].
    const char *message = argc >= 2 ? argv[1] : "salut din socket INET\n";
    // port este portul serverului; daca lipseste argv[2], folosim DEFAULT_PORT.
    int port = argc >= 3 ? atoi(argv[2]) : DEFAULT_PORT;

    // fd este descriptorul socket-ului TCP folosit pentru conectare la serverul local.
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == -1) {
        perror("socket");
        return EXIT_FAILURE;
    }

    // addr pastreaza adresa IPv4 127.0.0.1 si portul ales.
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("connect");
        close(fd);
        return EXIT_FAILURE;
    }

    write(fd, message, strlen(message));
    close(fd);
    return EXIT_SUCCESS;
}
