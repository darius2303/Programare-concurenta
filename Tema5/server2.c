/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 5: server2.c
 * Programul creaza un server TCP care se autentifica cu clientii folosind un fisier de credentiale
 * raspunde la cereri de timp, utilizator, mesaje simple si executie de comenzi, si tine un log al interactiunilor cu clientii
 */

#include <arpa/inet.h>   // htons
#include <ctype.h>       // isspace
#include <pwd.h>         // getpwuid, struct passwd
#include <stdio.h>       // printf, perror, fopen, fclose, fgets, fprintf, snprintf, sscanf, FILE
#include <stdlib.h>      // EXIT_SUCCESS, EXIT_FAILURE, exit
#include <string.h>      // strlen, strcmp, strncmp, strchr, memset, memmove, strncpy
#include <sys/socket.h>  // socket, bind, listen, accept, recv, send
#include <sys/types.h>   // pid_t, ssize_t, socklen_t
#include <sys/wait.h>    // waitpid, WIFEXITED, WEXITSTATUS
#include <time.h>        // time, localtime, strftime, time_t, struct tm
#include <unistd.h>      // close, fork, execl, pipe, dup2, read, getuid

#define PORT 8080 // portul unde serverul se va conecta cu clientul
#define BUFFER_SIZE 4096 // dimensiunea bufferului pentru trimitere si receptie
#define SMALL_SIZE 256 // dimensiunea bufferelor pentru username si parola
#define CREDENTIALS_PATH "credentials.txt" // calea catre fisierul de credentiale
#define LOG_PATH "logs.log" // calea catre fisierul de log-uri
#define TIME_BUFFER_SIZE 64 // dimensiunea bufferului pentru data si ora 
#define BACKLOG 5 // numarul maxim de conexiuni in asteptare
#define TIME_LEN 4 // lungimea comenzii TIME
#define USER_LEN 4 // lungimea comenzii USER
#define MSG_LEN 4 // lungimea prefixului pentru mesajele simple (MSG)
#define EXEC_LEN 5 // lungimea prefixului pentru comenzi de executie (EXEC)
#define EXIT_LEN 4 // lungimea comenzii EXIT
#define ECHO_LEN 9 // lungimea rezervata pentru mesajele de tip echo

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


// functie pentru a elimina spatiile de la inceputul si sfarsitul unui string
void remove_spaces(char *s) {
    // daca stringul este NULL nu facem nimic
    if (s == NULL) {
        return;
    }
    // eliminam spatiile de la inceputul stringului
    size_t start = 0;
    // folosim isspace pentru a verifica daca caracterul este un spatiu
    // iteram pana gasim primul caracter care nu este un spatiu 
    while (isspace((unsigned char)s[start])) {
        start++;
    }
    // daca am gasit un caracter care nu este un spatiu, mutam stringul in fata astfel incat sa eliminam spatiile de la inceput
    if (start > 0) {
        memmove(s, s + start, strlen(s + start) + 1);
    }
    // eliminam spatiile de la sfarsitul stringului
    size_t len = strlen(s);
    // iteram de la sfarsitul stringului spre inceput pana gasim primul caracter care nu este un spatiu
    // cat timp gasim spatii, inlocuim ultimul caracter cu null si scadem lungimea stringului
    while (len > 0 && isspace((unsigned char)s[len - 1])) {
        s[len - 1] = '\0';
        len--;
    }
}

// functie care scrie in fisierul de logs interactiunea dintre client si server impreuna cu data si ora la care a avut loc
void write_log(const char *client_text, const char *server_text)
{
    // deschidem fisierul de log in modul append pentru a adauga la finalul fisierului fara a sterge ce era deja acolo
    FILE *file = fopen(LOG_PATH, "a");
    // daca deschiderea fisierului esueaza, afisam eroare si iesim din functie
    if (file == NULL) {
        perror("fopen logs.log");
        return;
    }

    time_t now = time(NULL); // timpul curent
    struct tm *local = localtime(&now); // conversie la timp local
    char time_buffer[TIME_BUFFER_SIZE]; // buffer pentru data si ora

    // daca am obtinut timpul local, il formatam
    if (local != NULL) {
        (void)strftime(time_buffer, sizeof(time_buffer), "%Y-%m-%d %H:%M:%S", local);
    } else {
        // altfel scriem un text generic
        (void)snprintf(time_buffer, sizeof(time_buffer), "unknown-time");
    }

    // scriem in log mesajul primit de la client si raspunsul serverului
    if (fprintf(file, "[%s] CLIENT: %s\n", time_buffer, client_text) < 0) {
        perror("fprintf log client");
    }
    if (fprintf(file, "[%s] SERVER: %s\n", time_buffer, server_text) < 0) {
        perror("fprintf log server");
    }
    if (fprintf(file, "-----------------------------\n") < 0) {
        perror("fprintf log separator");
    }

    if (fclose(file) != 0) {
        perror("fclose logs.log");
    }
}

// functie care verifica daca username-ul si parola primite de la client corespund cu vreo pereche din fisierul de credentiale
int authenticate(const char *username, const char *password)
{
    // daca username-ul sau parola sunt NULL, returnam 0 pentru autentificare esuata
    if (username == NULL || password == NULL) {
        return 0;
    }
    // deschidem fisierul de credentiale pentru citire
    FILE *file = fopen(CREDENTIALS_PATH, "r");
    // daca deschiderea fisierului esueaza, afisam eroare si returnam 0 pentru autentificare esuata
    if (file == NULL) {
        perror("fopen credentials");
        return 0;
    }

    char line[SMALL_SIZE]; // buffer pentru citirea fiecarei linii din fisier

    // citim fisierul linie cu linie
    while (fgets(line, sizeof(line), file) != NULL) {
        // eliminam newline-ul de la sfarsitul liniei pentru a putea prelucra corect datele
        remove_newline(line);

        // cautam separatorul ':' dintre username si parola
        char *sep = strchr(line, ':');
        // daca nu gasim separatorul, linia este invalida, o ignoram si trecem la urmatoarea linie
        if (sep == NULL) {
            continue;
        }

        // separam linia in username si parola
        *sep = '\0';
        char *file_username = line; // username-ul din fisier este partea dinaintea separatorului
        char *file_password = sep + 1; // parola din fisier este partea de dupa separator

        // comparam datele din fisier cu cele primite de la client
        if (strcmp(username, file_username) == 0 && strcmp(password, file_password) == 0) {
            // daca am gasit o potrivire, autentificarea este reusita, inchidem fisierul si returnam 1
             if (fclose(file) != 0) {
                perror("fclose credentials");
            }
            return 1;
        }
    }
    // daca am ajuns la finalul fisierului fara sa gasim o potrivire, autentificarea a esuat, inchidem fisierul si returnam 0
     if (fclose(file) != 0) {
        perror("fclose credentials");
    }

    return 0;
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

// functie bazata pe my_system din Tema 3
// modificata pentru a capta output-ul generat de procesul copil si a-l returna in bufferul output, care va fi trimis clientului
// cream un pipeline pentru a capta output-ul generat de procesul copil, iar in copil redirectionam stdout si stderr catre capatul de scriere al pipe-ului folosind dup2
int my_system(const char *command, char *output, size_t output_size)
{
    // daca comanda sau output-ul sunt NULL sau daca output_size este 0, returnam eroare
    if (command == NULL || output == NULL || output_size == 0) {
        return -1;
    }

    // daca am primit o comanda goala, returnam eroare
    if (strlen(command) == 0) {
        (void)snprintf(output, output_size, "Comanda goala.");
        return -1;
    }
    // cream un pipe pentru a capta output-ul generat de procesul copil
    // pipefd[0] va fi folosit pentru citire, iar pipefd[1] pentru scriere
    int pipefd[2]; 

    // cream pipe-ul prin care copilul va trimite output-ul catre parinte, daca esueaza, afisam eroare si returnam -1
    if (pipe(pipefd) < 0) {
        perror("pipe");
        (void)snprintf(output, output_size, "Eroare la crearea pipe-ului.");
        return -1;
    }
    // creem procesul copil folosind fork
    pid_t pid = fork(); 

    // daca fork esueaza, inchidem pipe-ul si returnam eroare
    if (pid < 0) {
        perror("fork");

        if (close(pipefd[0]) != 0) {
            perror("close pipefd[0]");
        }
        if (close(pipefd[1]) != 0) {
            perror("close pipefd[1]");
        }

        (void)snprintf(output, output_size, "Eroare la crearea procesului copil.");
        return -1;
    }

    // daca suntem in procesul copil
    if (pid == 0) {
        // copilul nu citeste din pipe, deci inchidem capatul de citire
        if (close(pipefd[0]) != 0) {
            perror("close pipefd[0]");
            exit(EXIT_FAILURE);
        }
        // folosim dup2 pentru a redirectiona stdout si stderr catre capatul de scriere al pipe-ului
        // redirectionam stdout catre pipe
        if (dup2(pipefd[1], STDOUT_FILENO) < 0) {
            perror("dup2 stdout");
            exit(EXIT_FAILURE);
        }

        // redirectionam stderr catre acelasi pipe
        if (dup2(pipefd[1], STDERR_FILENO) < 0) {
            perror("dup2 stderr");
            exit(EXIT_FAILURE);
        }

        // dupa redirectionare, nu mai avem nevoie de descriptorul original asa ca il inchidem
        if (close(pipefd[1]) != 0) {
            perror("close pipefd[1]");
            exit(EXIT_FAILURE);
        }

        // executam comanda prin shell, exact cum am facut in tema 3
        execl("/bin/sh", "sh", "-c", command, (char *)NULL);

        // daca execl esueaza, afisam eroare si iesim
        perror("execl");
        exit(EXIT_FAILURE);
    }
    // daca suntem aici, inseamna ca ne aflam in procesul parinte
    // parintele nu scrie in pipe, deci inchidem capatul de scriere
    if (close(pipefd[1]) != 0) {
        perror("close pipefd[1]");
    }

    ssize_t total_read = 0; // variabila pentru a tine evidenta numarului total de bytes cititi din pipe
    ssize_t bytes_read = 0; // variabila pentru a stoca numarul de bytes cititi in fiecare iteratie

    // citim din pipe output-ul produs de comanda executata in copil
    // continuam pana cand nu mai exista date de citit sau bufferul este plin
    bytes_read = read(pipefd[0], output + total_read, output_size - 1 - (size_t)total_read);
    while (bytes_read > 0) {
        total_read += bytes_read;

        // ne oprim daca bufferul este aproape plin
        if ((size_t)total_read >= output_size - 1) {
            break;
        }

        bytes_read = read(pipefd[0], output + total_read, output_size - 1 - (size_t)total_read);
    }

    // incheiem stringul cu null
    output[total_read] = '\0';
    // inchidem capatul de citire al pipe-ului, am terminat de citit output-ul
     if (close(pipefd[0]) != 0) {
        perror("close pipefd[0]");
    }

    int status = 0; // variabila pentru a stoca statusul de iesire al procesului copil

    // asteptam terminarea procesului copil si returnam statusul
    if (waitpid(pid, &status, 0) < 0) {
        perror("waitpid");
        (void)snprintf(output, output_size, "Eroare la asteptarea procesului copil.");
        return -1;
    }

    return status;
}

int main()
{
    int server_fd; // descriptorul socket-ului serverului
    int client_fd; // descriptorul socket-ului clientului acceptat
    struct sockaddr_in server_addr; // adresa serverului
    struct sockaddr_in client_addr; // adresa clientului
    socklen_t client_len = sizeof(client_addr); // dimensiunea structurii client

    char recv_buffer[BUFFER_SIZE]; // buffer pentru datele primite
    char send_buffer[BUFFER_SIZE]; // buffer pentru raspunsurile trimise

    // cream socket-ul TCP IPv4
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    // daca crearea socketului esueaza, afisam eroare si iesim din program
    if (server_fd < 0) {
        perror("socket");
        return EXIT_FAILURE;
    }

    // initializam structurile de adresa cu 0
    memset(&server_addr, 0, sizeof(server_addr));
    memset(&client_addr, 0, sizeof(client_addr));

    // setam familia de adrese la IPv4
    server_addr.sin_family = AF_INET;
    // setam portul pe care asculta serverul
    server_addr.sin_port = htons(PORT);
    // serverul asculta pe toate interfetele disponibile
    server_addr.sin_addr.s_addr = INADDR_ANY;

    // asociem socket-ul serverului cu adresa si portul
    // daca bind esueaza, afisam eroare, inchidem socketul si iesim din program
    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind");
        if (close(server_fd) != 0) {
            perror("close server_fd");
        }
        return EXIT_FAILURE;
    }

    // punem serverul in stare de ascultare, adica pregatim socketul pentru a accepta conexiuni noi
    // daca listen esueaza, afisam eroare, inchidem socketul si iesim din program
    if (listen(server_fd, BACKLOG) < 0) {
        perror("listen");
        if (close(server_fd) != 0) {
            perror("close server_fd");
        }
        return EXIT_FAILURE;
    }
    // afisam un mesaj pentru a anunta ca serverul este pornit
    printf("::: Server2 ruleaza pe portul %d...\n", PORT);

    // acceptam o conexiune de la un client 
    client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_len);
    // daca accept esueaza, afisam eroare, inchidem socketul serverului si iesim din program
    if (client_fd < 0) {
        perror("accept");
        if (close(server_fd) != 0) {
            perror("close server_fd");
        }
        return EXIT_FAILURE;
    }

    printf("::: Client conectat.\n"); // afisam un mesaj pentru a anunta ca un client s-a conectat

    // mai intai primim mesajul de login de la client
    memset(recv_buffer, 0, sizeof(recv_buffer)); // golim bufferul de receptie inainte de a primi mesajul de login
    // primim mesajul de login de la client folosind recv
    ssize_t bytes_received = recv(client_fd, recv_buffer, sizeof(recv_buffer) - 1, 0); 
    // daca recv esueaza sau clientul inchide conexiunea, afisam eroare, inchidem socketurile si iesim din program
    if (bytes_received <= 0) {
        perror("recv login");
        if (close(client_fd) != 0) {
            perror("close client_fd");
        }
        if (close(server_fd) != 0) {
            perror("close server_fd");
        }
        return EXIT_FAILURE;
    }

    recv_buffer[bytes_received] = '\0'; // adaugam null la sfarsitul mesajului primit pentru a-l putea prelucra mai usor

    char username[SMALL_SIZE]; // buffer pentru username-ul extras din mesajul de login
    char password[SMALL_SIZE]; // buffer pentru parola extrasa din mesajul de login

    memset(username, 0, sizeof(username)); // golim bufferul pentru username inainte de a-l folosi
    memset(password, 0, sizeof(password)); // golim bufferul pentru parola inainte de a-l folosi

    // extragem username-ul si parola din mesajul de login
    // daca formatul mesajului de login este invalid, adica nu contine exact doua cuvinte dupa "LOGIN"
    // trimitem un mesaj de eroare clientului, inchidem conexiunea si iesim din program
    if (sscanf(recv_buffer, "LOGIN %255s %255s", username, password) != 2) {
        (void)snprintf(send_buffer, sizeof(send_buffer), "ERR Format login invalid");
        // trimitem mesajul de eroare clientului folosind send, daca send esueaza, afisam eroare
        if (send(client_fd, send_buffer, strlen(send_buffer), 0) < 0) {
            perror("send");
        }

        if (close(client_fd) != 0) {
            perror("close client_fd");
        }
        if (close(server_fd) != 0) {
            perror("close server_fd");
        }

        return EXIT_FAILURE;
    }

    // verificam daca datele de autentificare sunt valide folosind functia authenticate
    // daca autentificarea esueaza, trimitem un mesaj de eroare clientului, inchidem conexiunea si iesim din program
    if (authenticate(username, password) == 0) {
        (void)snprintf(send_buffer, sizeof(send_buffer), "ERR Credentiale invalide");
        // trimitem mesajul de eroare clientului folosind send, daca send esueaza, afisam eroare
        if (send(client_fd, send_buffer, strlen(send_buffer), 0) < 0) {
            perror("send");
        }

        write_log(recv_buffer, send_buffer); // scriem in log mesajul de login si raspunsul de eroare

        if (close(client_fd) != 0) {
            perror("close client_fd");
        }
        if (close(server_fd) != 0) {
            perror("close server_fd");
        }

        return EXIT_SUCCESS;
    }

    // daca autentificarea a reusit, trimitem un mesaj de succes clientului
    (void)snprintf(send_buffer, sizeof(send_buffer), "OK Autentificare reusita");
    // trimitem mesajul de succes clientului folosind send, daca send esueaza, afisam eroare, inchidem conexiunea si iesim din program
    if (send(client_fd, send_buffer, strlen(send_buffer), 0) < 0) {
        perror("send");

        if (close(client_fd) != 0) {
            perror("close client_fd");
        }
        if (close(server_fd) != 0) {
            perror("close server_fd");
        }

        return EXIT_FAILURE;
    }

    write_log(recv_buffer, send_buffer); // scriem in log mesajul de login si raspunsul de succes pentru autentificare

    // bucla principala in care procesam cererile clientului dupa autentificare
    while (1) {
        memset(recv_buffer, 0, sizeof(recv_buffer)); // golim bufferul de receptie inainte de a primi urmatoarea cerere de la client
        bytes_received = recv(client_fd, recv_buffer, sizeof(recv_buffer) - 1, 0); // primim cererea clientului folosind recv
        // daca recv esueaza, afisam eroare si iesim din bucla pentru a inchide conexiunea
        if (bytes_received < 0) {
            perror("recv");
            break;
        }
        // daca clientul inchide conexiunea, recv va returna 0, afisam un mesaj pentru a anunta ca clientul a inchis conexiunea si iesim din bucla
        if (bytes_received == 0) {
            printf("::: Clientul a inchis conexiunea.\n");
            break;
        }

        recv_buffer[bytes_received] = '\0'; // adaugam null la sfarsitul mesajului primit pentru a-l putea prelucra mai usor

        // daca clientul cere timpul curent
        // verificam daca mesajul primit este "TIME" folosind strncmp pentru a compara doar primele 4 caractere 
        // daca comanda este corecta, obtinem timpul curent si il trimitem clientului
        if (strncmp(recv_buffer, "TIME", TIME_LEN) == 0) {
            get_current_time(send_buffer, sizeof(send_buffer));

            if (send(client_fd, send_buffer, strlen(send_buffer), 0) < 0) {
                perror("send");
                break;
            }

            write_log(recv_buffer, send_buffer); // scriem in log cererea de timp si raspunsul cu timpul curent
        }
        // daca clientul cere utilizatorul curent
        // verificam daca mesajul primit este "USER" folosind strncmp pentru a compara doar primele 4 caractere
        // daca comanda este corecta, obtinem utilizatorul curent si il trimitem clientului
        else if (strncmp(recv_buffer, "USER", USER_LEN) == 0) {
            get_current_user(send_buffer, sizeof(send_buffer)); 

            if (send(client_fd, send_buffer, strlen(send_buffer), 0) < 0) {
                perror("send");
                break;
            }

            write_log(recv_buffer, send_buffer); // scriem in log cererea de utilizator si raspunsul cu numele utilizatorului curent
        }
        // daca clientul trimite un mesaj simplu, il procesam ca echo
        // verificam daca mesajul incepe cu "MSG " folosind strncmp pentru a compara doar primele 4 caractere
        else if (strncmp(recv_buffer, "MSG ", MSG_LEN) == 0) {
            // folosim snprintf pentru a construi mesajul de tip echo, adaugand prefixul "echo :: " in fata mesajului primit de la client
            // limitam lungimea mesajului de echo astfel incat sa nu depaseasca dimensiunea bufferului de trimitere, tinand cont si de lungimea prefixului "echo :: "
            (void)snprintf(send_buffer, sizeof(send_buffer), "echo :: %.*s", (int)(sizeof(send_buffer) - ECHO_LEN), recv_buffer + MSG_LEN);

            if (send(client_fd, send_buffer, strlen(send_buffer), 0) < 0) {
                perror("send");
                break;
            }

            write_log(recv_buffer, send_buffer); // scriem in log mesajul primit de la client si raspunsul de tip echo
        }
        // daca clientul cere executarea unei comenzi
        // verificam daca mesajul incepe cu "EXEC " folosind strncmp pentru a compara doar primele 5 caractere
        else if (strncmp(recv_buffer, "EXEC ", EXEC_LEN) == 0) {
            char command[BUFFER_SIZE]; // buffer pentru comanda extrasa din mesajul primit de la client

            // extragem doar comanda, fara prefixul EXEC
            strncpy(command, recv_buffer + EXEC_LEN, sizeof(command) - 1);
            command[sizeof(command) - 1] = '\0'; // setam null la sfarsitul comenzii 

            // curatam eventualele spatii inutile
            remove_spaces(command);

            // golim bufferul de raspuns inainte de executare
            memset(send_buffer, 0, sizeof(send_buffer));

            // executam comanda folosind functia my_system si capturam output-ul
            int status = my_system(command, send_buffer, sizeof(send_buffer));

            // daca a aparut o eroare si nu avem mesaj in buffer, construim unul de eroare generic
            if (status == -1) {
                if (strlen(send_buffer) == 0) {
                    (void)snprintf(send_buffer, sizeof(send_buffer), "Eroare la executarea comenzii.");
                }
            }
            // daca nu avem output, trimitem un mesaj explicit de eroare
            else if (strlen(send_buffer) == 0) {
                if (WIFEXITED(status)) {
                    (void)snprintf(send_buffer, sizeof(send_buffer), "Comanda executata. Fara output. Exit status = %d", WEXITSTATUS(status));
                } else {
                    (void)snprintf(send_buffer, sizeof(send_buffer), "Comanda executata. Fara output.");
                }
            }
            // trimitem output-ul comenzii clientului folosind send, daca send esueaza, afisam eroare si iesim din bucla
            if (send(client_fd, send_buffer, strlen(send_buffer), 0) < 0) {
                perror("send");
                break;
            }

            write_log(recv_buffer, send_buffer); // scriem in log comanda primita de la client si output-ul rezultat in urma executiei comenzii
        }
        // daca clientul vrea sa inchida conexiunea
        // verificam daca mesajul primit este "EXIT" folosind strncmp pentru a compara doar primele 4 caractere
        // daca comanda este corecta, trimitem un mesaj de confirmare clientului si iesim din bucla pentru a inchide conexiunea
        else if (strncmp(recv_buffer, "EXIT", EXIT_LEN) == 0) {
            (void)snprintf(send_buffer, sizeof(send_buffer), "Connection closed successfully.");
            // trimitem mesajul de confirmare clientului folosind send, daca send esueaza, afisam eroare
            if (send(client_fd, send_buffer, strlen(send_buffer), 0) < 0) {
                perror("send");
            }

            write_log(recv_buffer, send_buffer); // scriem in log cererea de inchidere a conexiunii si raspunsul de confirmare
            break;
        }
        // pentru orice alta comanda necunoscuta trimisa de client, raspundem cu un mesaj de eroare
        else {
            (void)snprintf(send_buffer, sizeof(send_buffer), "Comanda necunoscuta.");

            if (send(client_fd, send_buffer, strlen(send_buffer), 0) < 0) {
                perror("send");
                break;
            }

            write_log(recv_buffer, send_buffer); // scriem in log comanda necunoscuta primita de la client si raspunsul de eroare
        }
    }

    // inchidem conexiunea cu clientul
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
gcc server2.c -o server2

clang-tidy server2.c -- -std=c17
4 warnings generated.
Suppressed 4 warnings (4 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well

./server2
::: Server2 ruleaza pe portul 8080...
::: Client conectat.

cat logs.log

[2026-04-05 20:43:15] CLIENT: LOGIN darius 1234
[2026-04-05 20:43:15] SERVER: OK Autentificare reusita
-----------------------------
[2026-04-05 20:43:54] CLIENT: MSG mesaj
[2026-04-05 20:43:54] SERVER: echo :: mesaj
-----------------------------
[2026-04-05 20:43:59] CLIENT: TIME
[2026-04-05 20:43:59] SERVER: Sun 05 Apr 2026 20:43:59
-----------------------------
[2026-04-05 20:44:04] CLIENT: USER
[2026-04-05 20:44:04] SERVER: darius
-----------------------------
[2026-04-05 20:44:15] CLIENT: EXEC ls;pwd
[2026-04-05 20:44:15] SERVER: client1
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

-----------------------------
[2026-04-05 20:44:25] CLIENT: EXIT
[2026-04-05 20:44:25] SERVER: Connection closed successfully.
-----------------------------
*/