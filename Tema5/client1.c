/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 5: client1.c
 * Programul creaza un client TCP simplu care se conecteaza la server, trimite comenzi si afiseaza raspunsurile primite
 */

#include <arpa/inet.h>   // inet_addr, htons
#include <netinet/in.h>  // struct sockaddr_in
#include <stdio.h>       // printf, perror, fgets, stdin
#include <stdlib.h>      // EXIT_FAILURE, EXIT_SUCCESS
#include <string.h>      // strlen, strcmp, memset
#include <sys/socket.h>  // socket, connect, recv, send
#include <sys/types.h>   // ssize_t
#include <unistd.h>      // close

#define PORT 8080 // portul la care serverul clientul se va conecta
#define BUFFER_SIZE 1024 // dimensiunea bufferului pentru trimitere si receptie

// functie care elimina caracterul newline de la sfarsitul unui string
void remove_newline(char *str)
{
    size_t len; // variabila pentru a stoca lungimea string-ului
    // verificam daca str este NULL si daca da, iesim din functie
    if (str == NULL) {
        return;
    }

    len = strlen(str); // calculam lungimea string-ului folosind strlen()
    // daca ultimul caracter este newline, il inlocuim cu null pentru a marca sfarsitul string-ului
    if (len > 0 && str[len - 1] == '\n') {
        str[len - 1] = '\0';
    }
}


int main()
{
    int sockfd; // descriptorul socket-ului clientului
    struct sockaddr_in server_addr; // structura ce contine adresa serverului
    char send_buffer[BUFFER_SIZE]; // buffer pentru mesajele trimise catre server
    char recv_buffer[BUFFER_SIZE]; // buffer pentru raspunsurile primite de la server

    // cream un socket TCP IPv4
    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    // daca crearea socketului esueaza, afisam eroare si iesim din program
    if (sockfd < 0) {
        perror("socket");
        return EXIT_FAILURE;
    }

    // initializam structura cu 0 pentru a evita valori reziduale
    memset(&server_addr, 0, sizeof(server_addr));

    // specificam faptul ca folosim IPv4
    server_addr.sin_family = AF_INET;
    // setam portul serverului la care vrem sa ne conectam
    server_addr.sin_port = htons(PORT);
    // folosim adresa localhost pentru a ne conecta la serverul local
    server_addr.sin_addr.s_addr = inet_addr("127.0.0.1");

    // realizam conexiunea cu serverul, daca esueaza, afisam eroare, inchidem socketul si iesim din program
    if (connect(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("connect");
        if (close(sockfd) != 0) {
            perror("close sockfd");
        }
        return EXIT_FAILURE;
    }

    printf("::: Conectat la server.\n");
    printf("::: Scrie time, user sau orice alt mesaj.\n");
    printf("::: Scrie exit pentru inchidere.\n");

    // bucla in care citim mesaje de la tastatura si comunicam cu serverul
    while (1) {
        ssize_t bytes_received; // numarul de bytes primiti de la server

        printf(">>> "); // prompt pentru utilizator

        // citim mesajul introdus de utilizator
        if (fgets(send_buffer, sizeof(send_buffer), stdin) == NULL) {
            perror("fgets");
            break;
        }

        // eliminam newline-ul de la sfarsitul mesajului
        remove_newline(send_buffer);

        // daca utilizatorul a scris exit, inchidem clientul
        if (strcmp(send_buffer, "exit") == 0) {
            printf("::: Clientul inchide conexiunea.\n");
            break;
        }

        // trimitem mesajul catre server
        if (send(sockfd, send_buffer, strlen(send_buffer), 0) < 0) {
            perror("send");
            break;
        }

        // curatam bufferul inainte de a primi raspunsul
        memset(recv_buffer, 0, sizeof(recv_buffer));

        // primim raspunsul de la server
        bytes_received = recv(sockfd, recv_buffer, sizeof(recv_buffer) - 1, 0);

        // daca recv esueaza, iesim din bucla
        if (bytes_received < 0) {
            perror("recv");
            break;
        }

        // daca serverul a inchis conexiunea, afisam mesaj si iesim
        if (bytes_received == 0) {
            printf("::: Serverul a inchis conexiunea.\n");
            break;
        }

        // adaugam terminatorul de string
        recv_buffer[bytes_received] = '\0';

        // afisam raspunsul primit de la server
        printf("::: %s :::\n", recv_buffer);
    }

    // inchidem socket-ul clientului
    if (close(sockfd) != 0) {
        perror("close sockfd");
    }

    return EXIT_SUCCESS;
}
/*
gcc client1.c -o client1

clang-tidy client1.c -- -std=c17
4 warnings generated.
Suppressed 4 warnings (4 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well.

./client1
::: Conectat la server.
::: Scrie time, user sau orice alt mesaj.
::: Scrie exit pentru inchidere.
>>> time
::: Sun 05 Apr 2026 20:35:43 :::
>>> user
::: darius :::
>>> mesaj
::: echo :: mesaj :::
>>> exit
::: Clientul inchide conexiunea.
*/