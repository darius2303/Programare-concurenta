/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 5: client2.c
 * Programul creaza un client TCP care se autentifica la server, trimite comenzi pentru timp, utilizator, mesaje simple sau executie de comenzi, si afiseaza raspunsurile primite
 */
#include <arpa/inet.h>   // inet_addr, htons, struct sockaddr_in
#include <stdio.h>       // printf, perror, fgets, snprintf, stdin
#include <stdlib.h>      // EXIT_SUCCESS, EXIT_FAILURE, atoi
#include <string.h>      // strlen, memset, strncmp
#include <sys/socket.h>  // socket, connect, recv, send
#include <sys/types.h>   // ssize_t
#include <unistd.h>      // close

#define PORT 8080 // portul la care clientul se va conecta
#define BUFFER_SIZE 4096 // dimensiunea bufferului pentru trimitere si receptie
#define CMD_LEN 5 // lungimea prefixului pentru comenzi de executie
#define SMALL_SIZE 256 // dimensiunea bufferelor pentru username si parola
#define EXIT_OPTION 5 // optiunea din meniu pentru inchiderea conexiunii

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
    struct sockaddr_in server_addr; // structura cu adresa serverului

    char buffer[BUFFER_SIZE]; // buffer general pentru trimitere si receptie
    char username[SMALL_SIZE]; // username-ul introdus de utilizator
    char password[SMALL_SIZE]; // parola introdusa de utilizator

    // cream socket-ul TCP IPv4
    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    // daca crearea socketului esueaza, afisam eroare si iesim din program
     if (sockfd < 0) {
        perror("socket");
        return EXIT_FAILURE;
    }

    // initializam structura serverului cu 0
    memset(&server_addr, 0, sizeof(server_addr));

    // configuram adresa serverului: IPv4, portul dorit si localhost
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    server_addr.sin_addr.s_addr = inet_addr("127.0.0.1");

    // ne conectam la server
    if (connect(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("connect");
        if (close(sockfd) != 0) {
            perror("close sockfd");
        }
        return EXIT_FAILURE;
    }

    // citim datele de autentificare de la utilizator
    printf("Login: ");
    if (fgets(username, sizeof(username), stdin) == NULL) {
        perror("fgets username");
        if (close(sockfd) != 0) {
            perror("close sockfd");
        }
        return EXIT_FAILURE;
    }
    remove_newline(username);

    printf("Password: ");
    if (fgets(password, sizeof(password), stdin) == NULL) {
        perror("fgets password");
        if (close(sockfd) != 0) {
            perror("close sockfd");
        }
        return EXIT_FAILURE;
    }
    remove_newline(password);

    // construim mesajul de login in formatul asteptat de server
    (void)snprintf(buffer, sizeof(buffer), "LOGIN %s %s", username, password);

    // trimitem mesajul de login catre server
    if (send(sockfd, buffer, strlen(buffer), 0) < 0) {
        perror("send login");
        if (close(sockfd) != 0) {
            perror("close sockfd");
        }
        return EXIT_FAILURE;
    }

    // asteptam raspunsul serverului la autentificare
    memset(buffer, 0, sizeof(buffer));
    ssize_t bytes_received = recv(sockfd, buffer, sizeof(buffer) - 1, 0);

    if (bytes_received <= 0) {
        perror("recv login");
        if (close(sockfd) != 0) {
            perror("close sockfd");
        }
        return EXIT_FAILURE;
    }

    buffer[bytes_received] = '\0';

    // daca raspunsul nu incepe cu OK, autentificarea a esuat
    if (strncmp(buffer, "OK", 2) != 0) {
        printf("%s\n", buffer);

        if (close(sockfd) != 0) {
            perror("close sockfd");
        }

        return EXIT_FAILURE;
    }

    printf("%s\n", buffer);

    // dupa autentificare, afisam meniul si procesam optiunile utilizatorului
    while (1) {
    char input[BUFFER_SIZE - CMD_LEN];   // buffer pentru citirea optiunii sau a textului introdus
    char request[BUFFER_SIZE]; // buffer pentru cererea trimisa serverului

    // afisam meniul de optiuni pentru utilizator
    printf("\n");
    printf("1. Send Message\n");
    printf("2. Request Time\n");
    printf("3. Request User\n");
    printf("4. Execute Command\n");
    printf("5. Close Connection\n");
    printf("Select: ");

    // citim optiunea utilizatorului
    if (fgets(input, sizeof(input), stdin) == NULL) {
        perror("fgets menu");
        break;
    }

    int option = atoi(input); // convertim optiunea din string in int

    memset(request, 0, sizeof(request));

    switch (option) {
        case 1:
            // optiunea 1: trimitem un mesaj simplu catre server
            printf("Enter message: ");
            if (fgets(input, sizeof(input), stdin) == NULL) {
                perror("fgets message");
                break;
            }

            remove_newline(input);
            (void)snprintf(request, sizeof(request), "MSG %s", input);
            break;

        case 2:
            // optiunea 2: cerem timpul curent de pe server
            (void)snprintf(request, sizeof(request), "TIME");
            break;

        case 3:
            // optiunea 3: cerem utilizatorul curent de pe server
            (void)snprintf(request, sizeof(request), "USER");
            break;

        case 4:
            // optiunea 4: cerem executarea unei comenzi pe server
            printf("Enter command: ");
            if (fgets(input, sizeof(input), stdin) == NULL) {
                perror("fgets command");
                break;
            }

            remove_newline(input);
            (void)snprintf(request, sizeof(request), "EXEC %s", input);
            break;

        case EXIT_OPTION:
            // optiunea 5: inchidem conexiunea
            (void)snprintf(request, sizeof(request), "EXIT");
            break;

        default:
            // orice alta valoare este considerata optiune invalida
            printf("Optiune invalida.\n");
            continue;
    }

    // daca nu s-a construit nicio cerere valida, revenim la meniu
    if (strlen(request) == 0) {
        continue;
    }

    // trimitem cererea construita catre server
    if (send(sockfd, request, strlen(request), 0) < 0) {
        perror("send");
        break;
    }

    // asteptam raspunsul serverului
    memset(buffer, 0, sizeof(buffer));
    bytes_received = recv(sockfd, buffer, sizeof(buffer) - 1, 0);

    if (bytes_received < 0) {
        perror("recv");
        break;
    }

    if (bytes_received == 0) {
        printf("Serverul a inchis conexiunea.\n");
        break;
    }

    buffer[bytes_received] = '\0';

    // afisam raspunsul primit
    printf("::: %s :::\n", buffer);

    // daca utilizatorul a ales iesirea, iesim din bucla dupa afisarea raspunsului
    if (option == EXIT_OPTION) {
        break;
    }
}

    // inchidem socket-ul clientului
    if (close(sockfd) != 0) {
        perror("close sockfd");
    }

    return EXIT_SUCCESS;
}
/*
gcc client2.c -o client2

clang-tidy client2.c -- -std=c17
4 warnings generated.
Suppressed 4 warnings (4 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well.

./client2
Login: darius
Password: 1234
OK Autentificare reusita

1. Send Message
2. Request Time
3. Request User
4. Execute Command
5. Close Connection
Select: 1
Enter message: mesaj
::: echo :: mesaj :::

1. Send Message
2. Request Time
3. Request User
4. Execute Command
5. Close Connection
Select: 2
::: Sun 05 Apr 2026 20:43:59 :::

1. Send Message
2. Request Time
3. Request User
4. Execute Command
5. Close Connection
Select: 3
::: darius :::

1. Send Message
2. Request Time
3. Request User
4. Execute Command
5. Close Connection
Select: 4
Enter command: ls;pwd
::: client1
client1.c
client2
client2.c
credentials.txt
logs.log
server1
server1.c
server2
server2.c
/mnt/c/users/trombalau/pcd/tema5
 :::

1. Send Message
2. Request Time
3. Request User
4. Execute Command
5. Close Connection
Select: 5
::: Connection closed successfully. :::
*/