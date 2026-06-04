/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 5: server1.c
 * Programul creaza un server TCP simplu care raspunde la cereri de la clienti
 */

#include <arpa/inet.h>   // htons
#include <netinet/in.h>  // struct sockaddr_in, INADDR_ANY
#include <pwd.h>         // getpwuid, struct passwd
#include <stdio.h>       // printf, perror, snprintf
#include <stdlib.h>      // EXIT_FAILURE, EXIT_SUCCESS
#include <string.h>      // strlen, strcmp, memset
#include <sys/socket.h>  // socket, bind, listen, accept, recv, send
#include <sys/types.h>   // socklen_t
#include <time.h>        // time, localtime, strftime
#include <unistd.h>      // close, getuid

#define PORT 8080 // portul unde serverul se va conecta cu clientul
#define BUFFER_SIZE 1024 // dimensiunea bufferului pentru trimitere si receptie
#define BACKLOG 5 // numarul maxim de conexiuni in asteptare
#define ECHO_MAX_LEN 1000 // lungimea maxima a mesajului care va fi inclus in raspunsul echo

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


// functie care obtine timpul local curent si il transforma intr-un string
void get_current_time(char *buffer, size_t size)
{
    time_t now = time(NULL); // obtinem timpul curent in format brut
    struct tm *local = localtime(&now); // convertim timpul brut in timp local

    // daca localtime esueaza, scriem un mesaj de eroare in buffer
    if (local == NULL) {
        (void)snprintf(buffer, size, "Eroare la obtinerea timpului local.");
        return;
    }

    // formatam timpul intr-un string
    // daca strftime esueaza, afisam un mesaj de eroare
    if (strftime(buffer, size, "%a %d %b %Y %H:%M:%S", local) == 0) {
        (void)snprintf(buffer, size, "Eroare la formatarea timpului.");
    }
}

//functie care obtine numele utilizatorului curent al sistemului si il scrie in buffer
void get_current_user(char *buffer, size_t size)
{
    struct passwd *pw = getpwuid(getuid()); // obtinem datele despre utilizatorul curent dupa uid

    // daca nu am putut obtine utilizatorul, scriem un mesaj de eroare
    if (pw == NULL) {
        (void)snprintf(buffer, size, "Utilizator necunoscut.");
        return;
    }

    // copiem numele utilizatorului in buffer
    (void)snprintf(buffer, size, "%s", pw->pw_name);
}

int main()
{
    int server_fd; // descriptorul socket-ului serverului
    int client_fd; // descriptorul socket-ului clientului acceptat
    struct sockaddr_in server_addr; // structura pentru adresa serverului
    struct sockaddr_in client_addr; // structura pentru adresa clientului
    socklen_t client_len = sizeof(client_addr); // dimensiunea structurii client
    char recv_buffer[BUFFER_SIZE]; // buffer pentru mesajele primite de la client
    char send_buffer[BUFFER_SIZE]; // buffer pentru raspunsurile trimise clientului

    // cream un socket TCP IPv4
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    // daca crearea socketului esueaza, afisam eroare si iesim din program
     if (server_fd < 0) {
        perror("socket");
        return EXIT_FAILURE;
    }

    // initializam structura serverului cu 0 pentru a evita valori reziduale
    memset(&server_addr, 0, sizeof(server_addr));

    // setam familia de adrese la IPv4
    server_addr.sin_family = AF_INET;
    // setam portul pe care asculta serverul
    server_addr.sin_port = htons(PORT);
    // serverul asculta pe toate interfetele disponibile
    server_addr.sin_addr.s_addr = INADDR_ANY;

    // asociem socket-ul cu adresa si portul specificate
    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind");
        if (close(server_fd) != 0) {
            perror("close");
        }
        return EXIT_FAILURE;
    }

    // punem socket-ul in stare de ascultare pentru conexiuni noi
    if (listen(server_fd, BACKLOG) < 0) {
        perror("listen");
        if (close(server_fd) != 0) {
            perror("close");
        }
        return EXIT_FAILURE;
    }

    printf("::: Serverul ruleaza pe portul %d si asteapta conexiuni...\n", PORT);

    // acceptam o conexiune de la un client
    client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_len);
    if (client_fd < 0) {
        perror("accept");
        if (close(server_fd) != 0) {
            perror("close");
        }
        return EXIT_FAILURE;
    }

    printf("::: Client conectat.\n");

    // bucla principala in care serverul primeste cereri si trimite raspunsuri
    while (1) {
        ssize_t bytes_received; // numarul de bytes primiti de la client

        // curatam bufferul de receptie inainte de fiecare citire
        memset(recv_buffer, 0, sizeof(recv_buffer));

        // citim mesajul trimis de client
        bytes_received = recv(client_fd, recv_buffer, sizeof(recv_buffer) - 1, 0);

        // daca recv esueaza, afisam eroare si iesim din bucla
        if (bytes_received < 0) {
            perror("recv");
            break;
        }

        // daca recv intoarce 0, clientul a inchis conexiunea
        if (bytes_received == 0) {
            printf("::: Clientul a inchis conexiunea.\n");
            break;
        }

        // terminam stringul primit cu null pentru a-l putea prelucra sigur
        recv_buffer[bytes_received] = '\0';

        // eliminam newline-ul daca mesajul a fost citit de client cu fgets
        remove_newline(recv_buffer);

        // verificam ce comanda a trimis clientul
        if (strcmp(recv_buffer, "time") == 0) {
            // daca a cerut timpul, obtinem timpul local
            get_current_time(send_buffer, sizeof(send_buffer));
            printf("::: Sending current time to client...\n");
        } else if (strcmp(recv_buffer, "user") == 0) {
            // daca a cerut utilizatorul curent, il obtinem
            get_current_user(send_buffer, sizeof(send_buffer));
            printf("::: Sending current user to client...\n");
        } else {
            // pentru orice alt mesaj, trimitem inapoi un raspuns de tip echo
            (void)snprintf(send_buffer, sizeof(send_buffer), "echo :: %.*s", ECHO_MAX_LEN, recv_buffer);
            printf("::: Sending some echo to client...\n");
        }

        // trimitem raspunsul catre client
        if (send(client_fd, send_buffer, strlen(send_buffer), 0) < 0) {
            perror("send");
            break;
        }
    }

    // inchidem socket-ul asociat clientului
    if (close(client_fd) != 0) {
        perror("close client_fd");
    }

    // inchidem socket-ul serverului
    if (close(server_fd) != 0) {
        perror("close server_fd");
    }

    return EXIT_SUCCESS;
}
/*
gcc server1.c -o server1

clang-tidy server1.c -- -std=c17
4 warnings generated.
Suppressed 4 warnings (4 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well

./server1
::: Serverul ruleaza pe portul 8080 si asteapta conexiuni...
::: Client conectat.
::: Sending current time to client...
::: Sending current user to client...
::: Sending some echo to client...
::: Clientul a inchis conexiunea.
*/