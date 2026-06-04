/**
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 10: p2_server
 * Programul implementeaza un server TCP care gestioneaza mai multi clienti simultan.
 * Fiecare client poate trimite comenzi text simple, iar serverul raspunde cu rezultatul procesarii.
 * Comenzile acceptate sunt:
 *  UPPER text    -> transforma textul in litere mari
 *  LOWER text    -> transforma textul in litere mici
 * REVERSE text  -> inverseaza textul
 * COUNT text    -> numara caracterele
 * STATS text    -> numara litere, cifre si spatii
 * QUIT          -> inchide conexiunea
 */

#define _XOPEN_SOURCE 700 // Pentru a avea definita struct option in getopt.h.

#include <arpa/inet.h>   // inet_ntop(), htonl(), htons() si ntohs().
#include <ctype.h>       // toupper(), tolower(), isalpha(), isdigit() si isspace().
#include <errno.h>       // errno si EINTR pentru select() intrerupt.
#include <netinet/in.h>  // struct sockaddr_in si INADDR_ANY pentru socket-uri IPv4.
#include <pthread.h>     // pthread_create(), pthread_detach() si pthread_t.
#include <signal.h>      // sigaction(), SIGINT si sig_atomic_t.
#include <stdint.h>      // uint16_t pentru conversia portului.
#include <stdio.h>       // printf(), perror() si snprintf().
#include <stdlib.h>      // EXIT_SUCCESS, EXIT_FAILURE, atoi(), malloc() si free().
#include <string.h>      // strlen(), memset(), strcmp(), strncmp() si strncat().
#include <sys/select.h>  // select(), fd_set, FD_ZERO, FD_SET si FD_ISSET.
#include <sys/socket.h>  // socket(), bind(), listen(), accept(), send(), recv(), setsockopt().
#include <unistd.h>      // close().

#define DEFAULT_PORT 8080 // Portul TCP implicit pentru server.
#define BUFFER_SIZE 1024  // Marimea folosita pentru bufferele de cerere si raspuns.
#define LISTEN_BACKLOG 10 // Cati clienti pot astepta in coada de listen().

// running devine 0 cand se apasa Ctrl+C.
static volatile sig_atomic_t running = 1;

// Aceasta structura grupeaza socket-ul clientului cu adresa clientului.
struct client_info {
    // client_fd este socket-ul conectat folosit de un thread de client.
    int client_fd;
    // address pastreaza IP-ul si portul acelui client.
    struct sockaddr_in address;
};

// handle_sigint este handlerul de semnal folosit doar ca sa opreasca bucla principala.
static void handle_sigint(int signum)
{
    (void)signum;
    running = 0;
}

// trim_newline elimina '\n' si '\r' de la finalul unei comenzi primite.
static void trim_newline(char *text)
{
    // length porneste de la finalul sirului si merge inapoi.
    size_t length = strlen(text);
    while (length > 0 && (text[length - 1] == '\n' || text[length - 1] == '\r')) {
        text[length - 1] = '\0';
        length--;
    }
}

// process_message aplica o comanda text si pune rezultatul in output.
static void process_message(const char *input, char *output, size_t output_size)
{
    // Aceasta functie verifica mesajul de la client si scrie raspunsul in output.
    if (strncmp(input, "UPPER ", 6) == 0) {
        // text pointeaza dupa numele comenzii, deci procesam doar mesajul util.
        const char *text = input + 6;
        snprintf(output, output_size, "UPPER rezultat: ");
        // prefix_length spune de unde trebuie sa inceapa textul convertit in output.
        size_t prefix_length = strlen(output);

        for (size_t i = 0; text[i] != '\0' && prefix_length + i + 1 < output_size; i++) {
            output[prefix_length + i] = (char)toupper((unsigned char)text[i]);
            output[prefix_length + i + 1] = '\0';
        }
    } else if (strncmp(input, "LOWER ", 6) == 0) {
        // Pentru LOWER folosim aceeasi idee, dar cu tolower().
        const char *text = input + 6;
        snprintf(output, output_size, "LOWER rezultat: ");
        size_t prefix_length = strlen(output);

        for (size_t i = 0; text[i] != '\0' && prefix_length + i + 1 < output_size; i++) {
            output[prefix_length + i] = (char)tolower((unsigned char)text[i]);
            output[prefix_length + i + 1] = '\0';
        }
    } else if (strncmp(input, "REVERSE ", 8) == 0) {
        // REVERSE copiaza textul de la final spre inceput.
        const char *text = input + 8;
        size_t length = strlen(text);
        snprintf(output, output_size, "REVERSE rezultat: ");
        size_t prefix_length = strlen(output);

        for (size_t i = 0; i < length && prefix_length + i + 1 < output_size; i++) {
            output[prefix_length + i] = text[length - 1 - i];
            output[prefix_length + i + 1] = '\0';
        }
    } else if (strncmp(input, "COUNT ", 6) == 0) {
        // COUNT foloseste strlen() ca sa numere textul ramas.
        const char *text = input + 6;
        snprintf(output, output_size, "COUNT rezultat: %zu caractere", strlen(text));
    } else if (strncmp(input, "STATS ", 6) == 0) {
        // STATS numara separat literele, cifrele si spatiile.
        const char *text = input + 6;
        int letters = 0;
        int digits = 0;
        int spaces = 0;

        for (size_t i = 0; text[i] != '\0'; i++) {
            if (isalpha((unsigned char)text[i])) {
                letters++;
            } else if (isdigit((unsigned char)text[i])) {
                digits++;
            } else if (isspace((unsigned char)text[i])) {
                spaces++;
            }
        }

        snprintf(output, output_size,
                 "STATS rezultat: litere=%d, cifre=%d, spatii=%d",
                 letters, digits, spaces);
    } else {
        snprintf(output, output_size,
                 "Comanda necunoscuta. Foloseste UPPER, LOWER, REVERSE, COUNT, STATS sau QUIT.");
    }
}

// client_thread ruleaza pentru un client si raspunde la comenzi pana la QUIT/deconectare.
static void *client_thread(void *arg)
{
    // info este alocat in main si contine datele clientului conectat.
    struct client_info *info = (struct client_info *)arg;
    // client_fd este copiat inainte de free(info), fiindca threadul inca are nevoie de socket.
    int client_fd = info->client_fd;

    // ip si port sunt folosite doar pentru mesajele afisate de server.
    char ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &info->address.sin_addr, ip, sizeof(ip));
    int port = ntohs(info->address.sin_port);

    printf("Client conectat din %s:%d\n", ip, port);
    free(info);

    // hello este trimis o singura data cand clientul se conecteaza.
    const char *hello = "Server Tema 10. Comenzi: UPPER, LOWER, REVERSE, COUNT, STATS, QUIT\n";
    send(client_fd, hello, strlen(hello), 0);

    while (1) {
        // buffer pastreaza o comanda primita de la acest client.
        char buffer[BUFFER_SIZE];
        // bytes arata cat a citit recv() sau daca s-a deconectat clientul.
        ssize_t bytes = recv(client_fd, buffer, sizeof(buffer) - 1, 0);

        if (bytes == 0) {
            printf("Client deconectat: %s:%d\n", ip, port);
            break;
        }

        if (bytes < 0) {
            perror("recv");
            break;
        }

        buffer[bytes] = '\0';
        trim_newline(buffer);

        if (strcmp(buffer, "QUIT") == 0) {
            const char *bye = "Conexiune inchisa.\n";
            send(client_fd, bye, strlen(bye), 0);
            break;
        }

        // response pastreaza raspunsul construit de process_message().
        char response[BUFFER_SIZE];
        process_message(buffer, response, sizeof(response));
        strncat(response, "\n", sizeof(response) - strlen(response) - 1);
        send(client_fd, response, strlen(response), 0);
    }

    close(client_fd);
    return NULL;
}

// create_server_socket creeaza, leaga si porneste socket-ul TCP de ascultare.
static int create_server_socket(int port)
{
    // server_fd este socket-ul principal care asculta conexiuni.
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1) {
        perror("socket");
        return -1;
    }

    // reuse ajuta la repornirea serverului fara sa asteptam starea veche a portului.
    int reuse = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) == -1) {
        perror("setsockopt");
        close(server_fd);
        return -1;
    }

    // server_addr pastreaza 0.0.0.0 si portul, ca serverul sa accepte orice interfata locala.
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    server_addr.sin_port = htons((uint16_t)port);

    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1) {
        perror("bind");
        close(server_fd);
        return -1;
    }

    if (listen(server_fd, LISTEN_BACKLOG) == -1) {
        perror("listen");
        close(server_fd);
        return -1;
    }

    return server_fd;
}

// main porneste serverul si creeaza cate un thread detasat pentru fiecare client conectat.
int main(int argc, char **argv)
{
    // port poate fi primit din argv[1], altfel se foloseste DEFAULT_PORT.
    int port = argc >= 2 ? atoi(argv[1]) : DEFAULT_PORT;

    // sa leaga SIGINT de handle_sigint() pentru oprirea cu Ctrl+C.
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_sigint;
    sigaction(SIGINT, &sa, NULL);

    // server_fd este urmarit de select() pentru conexiuni noi de la clienti.
    int server_fd = create_server_socket(port);
    if (server_fd == -1) {
        return EXIT_FAILURE;
    }

    printf("Serverul TCP ruleaza pe portul %d. Oprire: Ctrl+C\n", port);

    while (running) {
        // read_fds are doar socket-ul serverului, deoarece clientii sunt gestionati in threaduri.
        fd_set read_fds;
        FD_ZERO(&read_fds);
        FD_SET(server_fd, &read_fds);

        // ready spune daca socket-ul de ascultare are un client in asteptare.
        int ready = select(server_fd + 1, &read_fds, NULL, NULL, NULL);
        if (ready == -1) {
            if (errno == EINTR) {
                continue;
            }
            perror("select");
            break;
        }

        if (FD_ISSET(server_fd, &read_fds)) {
            // info este trimis catre noul thread, ca fiecare client sa aiba datele lui.
            struct client_info *info = malloc(sizeof(*info));
            if (info == NULL) {
                perror("malloc");
                continue;
            }

            // addr_len este cerut de accept() pentru completarea adresei clientului.
            socklen_t addr_len = sizeof(info->address);
            info->client_fd = accept(server_fd, (struct sockaddr *)&info->address, &addr_len);
            if (info->client_fd == -1) {
                perror("accept");
                free(info);
                continue;
            }

            // tid este id-ul noului thread care gestioneaza acest client.
            pthread_t tid;
            if (pthread_create(&tid, NULL, client_thread, info) != 0) {
                perror("pthread_create");
                close(info->client_fd);
                free(info);
                continue;
            }

            // Thread-ul este detasat: nu mai trebuie apelat pthread_join pentru el.
            pthread_detach(tid);
        }
    }

    close(server_fd);
    printf("Server oprit.\n");
    return EXIT_SUCCESS;
}
/*
gcc -Wall -Wextra -Wpedantic -g -std=c11 -D_XOPEN_SOURCE=700 -pthread -lrt -pthread -o p2_server p2_server.c

./p2_server
Serverul TCP ruleaza pe portul 8080. Oprire: Ctrl+C
Client conectat din 127.0.0.1:54900
Client conectat din 127.0.0.1:54912
Client conectat din 127.0.0.1:54928
^CServer oprit.

clang-tidy p2_server.c -- -Wall -Wextra -Wpedantic -g -std=c11 -D_XOPEN_SOURCE=700 -pthread -lrt
1 warning generated.
Suppressed 1 warnings (1 with check filters).

valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./p2_server
==17539== Memcheck, a memory error detector
==17539== Copyright (C) 2002-2022, and GNU GPL'd, by Julian Seward et al.
==17539== Using Valgrind-3.22.0 and LibVEX; rerun with -h for copyright info
==17539== Command: ./p2_server
==17539==
Serverul TCP ruleaza pe portul 8080. Oprire: Ctrl+C
^CServer oprit.
==17539==
==17539== HEAP SUMMARY:
==17539==     in use at exit: 0 bytes in 0 blocks
==17539==   total heap usage: 1 allocs, 1 frees, 1,024 bytes allocated
==17539==
==17539== All heap blocks were freed -- no leaks are possible
==17539==
==17539== For lists of detected and suppressed errors, rerun with: -s
==17539== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)

valgrind --tool=helgrind ./p2_server
==17545== Helgrind, a thread error detector
==17545== Copyright (C) 2007-2017, and GNU GPL'd, by OpenWorks LLP et al.
==17545== Using Valgrind-3.22.0 and LibVEX; rerun with -h for copyright info
==17545== Command: ./p2_server
==17545==
Serverul TCP ruleaza pe portul 8080. Oprire: Ctrl+C
^CServer oprit.
==17545==
==17545== Use --history-level=approx or =none to gain increased speed, at
==17545== the cost of reduced accuracy of conflicting-access information
==17545== For lists of detected and suppressed errors, rerun with: -s
==17545== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)


sudo tshark -i lo -f "tcp port 8080" -w p2_capture.pcapng
[sudo] password for darius:
Running as user "root" and group "root". This could be dangerous.
Capturing on 'Loopback: lo'
27 ^C

tshark -r p2_capture.pcapng
    1 0.000000000    127.0.0.1 → 127.0.0.1    TCP 74 44514 → 8080 [SYN] Seq=0 Win=65495 Len=0 MSS=65495 SACK_PERM TSval=1607263693 TSecr=0 WS=128
    2 0.000414303    127.0.0.1 → 127.0.0.1    TCP 74 8080 → 44514 [SYN, ACK] Seq=0 Ack=1 Win=65483 Len=0 MSS=65495 SACK_PERM TSval=1607263694 TSecr=1607263693 WS=128
    3 0.000426003    127.0.0.1 → 127.0.0.1    TCP 66 44514 → 8080 [ACK] Seq=1 Ack=1 Win=65536 Len=0 TSval=1607263694 TSecr=1607263694
    4 0.000829606    127.0.0.1 → 127.0.0.1    TCP 133 8080 → 44514 [PSH, ACK] Seq=1 Ack=1 Win=65536 Len=67 TSval=1607263694 TSecr=1607263694
    5 0.000858506    127.0.0.1 → 127.0.0.1    TCP 66 44514 → 8080 [ACK] Seq=1 Ack=68 Win=65536 Len=0 TSval=1607263694 TSecr=1607263694
    6 5.578328299    127.0.0.1 → 127.0.0.1    TCP 78 44514 → 8080 [PSH, ACK] Seq=1 Ack=68 Win=65536 Len=12 TSval=1607269271 TSecr=1607263694
    7 5.578365703    127.0.0.1 → 127.0.0.1    TCP 66 8080 → 44514 [ACK] Seq=68 Ack=13 Win=65536 Len=0 TSval=1607269271 TSecr=1607269271
    8 5.578434011    127.0.0.1 → 127.0.0.1    TCP 88 8080 → 44514 [PSH, ACK] Seq=68 Ack=13 Win=65536 Len=22 TSval=1607269272 TSecr=1607269271
    9 5.578460614    127.0.0.1 → 127.0.0.1    TCP 66 44514 → 8080 [ACK] Seq=13 Ack=90 Win=65536 Len=0 TSval=1607269272 TSecr=1607269272
   10 9.661596911    127.0.0.1 → 127.0.0.1    TCP 78 44514 → 8080 [PSH, ACK] Seq=13 Ack=90 Win=65536 Len=12 TSval=1607273355 TSecr=1607269272
   11 9.661683520    127.0.0.1 → 127.0.0.1    TCP 88 8080 → 44514 [PSH, ACK] Seq=90 Ack=25 Win=65536 Len=22 TSval=1607273355 TSecr=1607273355
   12 9.661717323    127.0.0.1 → 127.0.0.1    TCP 66 44514 → 8080 [ACK] Seq=25 Ack=112 Win=65536 Len=0 TSval=1607273355 TSecr=1607273355
   13 14.523436914    127.0.0.1 → 127.0.0.1    TCP 80 44514 → 8080 [PSH, ACK] Seq=25 Ack=112 Win=65536 Len=14 TSval=1607278217 TSecr=1607273355
   14 14.523517413    127.0.0.1 → 127.0.0.1    TCP 90 8080 → 44514 [PSH, ACK] Seq=112 Ack=39 Win=65536 Len=24 TSval=1607278217 TSecr=1607278217
   15 14.523555512    127.0.0.1 → 127.0.0.1    TCP 66 44514 → 8080 [ACK] Seq=39 Ack=136 Win=65536 Len=0 TSval=1607278217 TSecr=1607278217
   16 18.641501568    127.0.0.1 → 127.0.0.1    TCP 85 44514 → 8080 [PSH, ACK] Seq=39 Ack=136 Win=65536 Len=19 TSval=1607282335 TSecr=1607278217
   17 18.641587465    127.0.0.1 → 127.0.0.1    TCP 95 8080 → 44514 [PSH, ACK] Seq=136 Ack=58 Win=65536 Len=29 TSval=1607282335 TSecr=1607282335
   18 18.641618163    127.0.0.1 → 127.0.0.1    TCP 66 44514 → 8080 [ACK] Seq=58 Ack=165 Win=65536 Len=0 TSval=1607282335 TSecr=1607282335
   19 24.642849434    127.0.0.1 → 127.0.0.1    TCP 85 44514 → 8080 [PSH, ACK] Seq=58 Ack=165 Win=65536 Len=19 TSval=1607288336 TSecr=1607282335
   20 24.642945229    127.0.0.1 → 127.0.0.1    TCP 111 8080 → 44514 [PSH, ACK] Seq=165 Ack=77 Win=65536 Len=45 TSval=1607288336 TSecr=1607288336
   21 24.642984027    127.0.0.1 → 127.0.0.1    TCP 66 44514 → 8080 [ACK] Seq=77 Ack=210 Win=65536 Len=0 TSval=1607288336 TSecr=1607288336
   22 27.284097666    127.0.0.1 → 127.0.0.1    TCP 71 44514 → 8080 [PSH, ACK] Seq=77 Ack=210 Win=65536 Len=5 TSval=1607290977 TSecr=1607288336
   23 27.284206569    127.0.0.1 → 127.0.0.1    TCP 85 8080 → 44514 [PSH, ACK] Seq=210 Ack=82 Win=65536 Len=19 TSval=1607290977 TSecr=1607290977
   24 27.284237069    127.0.0.1 → 127.0.0.1    TCP 66 44514 → 8080 [ACK] Seq=82 Ack=229 Win=65536 Len=0 TSval=1607290977 TSecr=1607290977
   25 27.284250269    127.0.0.1 → 127.0.0.1    TCP 66 8080 → 44514 [FIN, ACK] Seq=229 Ack=82 Win=65536 Len=0 TSval=1607290977 TSecr=1607290977
   26 27.284311771    127.0.0.1 → 127.0.0.1    TCP 66 44514 → 8080 [FIN, ACK] Seq=82 Ack=230 Win=65536 Len=0 TSval=1607290977 TSecr=1607290977
   27 27.284328571    127.0.0.1 → 127.0.0.1    TCP 66 8080 → 44514 [ACK] Seq=230 Ack=83 Win=65536 Len=0 TSval=1607290977 TSecr=1607290977

tshark -r p2_capture.pcapng -Y "tcp.len > 0" -x
0000  00 00 00 00 00 00 00 00 00 00 00 00 08 00 45 00   ..............E.
0010  00 77 a5 39 40 00 40 06 97 45 7f 00 00 01 7f 00   .w.9@.@..E......
0020  00 01 1f 90 ad e2 6b 68 34 98 6b 20 86 83 80 18   ......kh4.k ....
0030  02 00 fe 6b 00 00 01 01 08 0a 5f cc e5 ce 5f cc   ...k......_..._.
0040  e5 ce 53 65 72 76 65 72 20 54 65 6d 61 20 31 30   ..Server Tema 10
0050  2e 20 43 6f 6d 65 6e 7a 69 3a 20 55 50 50 45 52   . Comenzi: UPPER
0060  2c 20 4c 4f 57 45 52 2c 20 52 45 56 45 52 53 45   , LOWER, REVERSE
0070  2c 20 43 4f 55 4e 54 2c 20 53 54 41 54 53 2c 20   , COUNT, STATS,
0080  51 55 49 54 0a                                    QUIT.

0000  00 00 00 00 00 00 00 00 00 00 00 00 08 00 45 00   ..............E.
0010  00 40 e2 a1 40 00 40 06 5a 14 7f 00 00 01 7f 00   .@..@.@.Z.......
0020  00 01 ad e2 1f 90 6b 20 86 83 6b 68 34 db 80 18   ......k ..kh4...
0030  02 00 fe 34 00 00 01 01 08 0a 5f cc fb 97 5f cc   ...4......_..._.
0040  e5 ce 55 50 50 45 52 20 73 61 6c 75 74 0a         ..UPPER salut.

0000  00 00 00 00 00 00 00 00 00 00 00 00 08 00 45 00   ..............E.
0010  00 4a a5 3b 40 00 40 06 97 70 7f 00 00 01 7f 00   .J.;@.@..p......
0020  00 01 1f 90 ad e2 6b 68 34 db 6b 20 86 8f 80 18   ......kh4.k ....
0030  02 00 fe 3e 00 00 01 01 08 0a 5f cc fb 98 5f cc   ...>......_..._.
0040  fb 97 55 50 50 45 52 20 72 65 7a 75 6c 74 61 74   ..UPPER rezultat
0050  3a 20 53 41 4c 55 54 0a                           : SALUT.

0000  00 00 00 00 00 00 00 00 00 00 00 00 08 00 45 00   ..............E.
0010  00 40 e2 a3 40 00 40 06 5a 12 7f 00 00 01 7f 00   .@..@.@.Z.......
0020  00 01 ad e2 1f 90 6b 20 86 8f 6b 68 34 f1 80 18   ......k ..kh4...
0030  02 00 fe 34 00 00 01 01 08 0a 5f cd 0b 8b 5f cc   ...4......_..._.
0040  fb 98 4c 4f 57 45 52 20 73 61 6c 75 74 0a         ..LOWER salut.

0000  00 00 00 00 00 00 00 00 00 00 00 00 08 00 45 00   ..............E.
0010  00 4a a5 3c 40 00 40 06 97 6f 7f 00 00 01 7f 00   .J.<@.@..o......
0020  00 01 1f 90 ad e2 6b 68 34 f1 6b 20 86 9b 80 18   ......kh4.k ....
0030  02 00 fe 3e 00 00 01 01 08 0a 5f cd 0b 8b 5f cd   ...>......_..._.
0040  0b 8b 4c 4f 57 45 52 20 72 65 7a 75 6c 74 61 74   ..LOWER rezultat
0050  3a 20 73 61 6c 75 74 0a                           : salut.

0000  00 00 00 00 00 00 00 00 00 00 00 00 08 00 45 00   ..............E.
0010  00 42 e2 a5 40 00 40 06 5a 0e 7f 00 00 01 7f 00   .B..@.@.Z.......
0020  00 01 ad e2 1f 90 6b 20 86 9b 6b 68 35 07 80 18   ......k ..kh5...
0030  02 00 fe 36 00 00 01 01 08 0a 5f cd 1e 89 5f cd   ...6......_..._.
0040  0b 8b 52 45 56 45 52 53 45 20 61 62 63 64 65 0a   ..REVERSE abcde.

0000  00 00 00 00 00 00 00 00 00 00 00 00 08 00 45 00   ..............E.
0010  00 4c a5 3d 40 00 40 06 97 6c 7f 00 00 01 7f 00   .L.=@.@..l......
0020  00 01 1f 90 ad e2 6b 68 35 07 6b 20 86 a9 80 18   ......kh5.k ....
0030  02 00 fe 40 00 00 01 01 08 0a 5f cd 1e 89 5f cd   ...@......_..._.
0040  1e 89 52 45 56 45 52 53 45 20 72 65 7a 75 6c 74   ..REVERSE rezult
0050  61 74 3a 20 65 64 63 62 61 0a                     at: edcba.

0000  00 00 00 00 00 00 00 00 00 00 00 00 08 00 45 00   ..............E.
0010  00 47 e2 a7 40 00 40 06 5a 07 7f 00 00 01 7f 00   .G..@.@.Z.......
0020  00 01 ad e2 1f 90 6b 20 86 a9 6b 68 35 1f 80 18   ......k ..kh5...
0030  02 00 fe 3b 00 00 01 01 08 0a 5f cd 2e 9f 5f cd   ...;......_..._.
0040  1e 89 43 4f 55 4e 54 20 61 6e 61 20 61 72 65 20   ..COUNT ana are
0050  6d 65 72 65 0a                                    mere.

0000  00 00 00 00 00 00 00 00 00 00 00 00 08 00 45 00   ..............E.
0010  00 51 a5 3e 40 00 40 06 97 66 7f 00 00 01 7f 00   .Q.>@.@..f......
0020  00 01 1f 90 ad e2 6b 68 35 1f 6b 20 86 bc 80 18   ......kh5.k ....
0030  02 00 fe 45 00 00 01 01 08 0a 5f cd 2e 9f 5f cd   ...E......_..._.
0040  2e 9f 43 4f 55 4e 54 20 72 65 7a 75 6c 74 61 74   ..COUNT rezultat
0050  3a 20 31 32 20 63 61 72 61 63 74 65 72 65 0a      : 12 caractere.

0000  00 00 00 00 00 00 00 00 00 00 00 00 08 00 45 00   ..............E.
0010  00 47 e2 a9 40 00 40 06 5a 05 7f 00 00 01 7f 00   .G..@.@.Z.......
0020  00 01 ad e2 1f 90 6b 20 86 bc 6b 68 35 3c 80 18   ......k ..kh5<..
0030  02 00 fe 3b 00 00 01 01 08 0a 5f cd 46 10 5f cd   ...;......_.F._.
0040  2e 9f 53 54 41 54 53 20 61 6e 61 20 61 72 65 20   ..STATS ana are
0050  70 65 72 65 0a                                    pere.

0000  00 00 00 00 00 00 00 00 00 00 00 00 08 00 45 00   ..............E.
0010  00 61 a5 3f 40 00 40 06 97 55 7f 00 00 01 7f 00   .a.?@.@..U......
0020  00 01 1f 90 ad e2 6b 68 35 3c 6b 20 86 cf 80 18   ......kh5<k ....
0030  02 00 fe 55 00 00 01 01 08 0a 5f cd 46 10 5f cd   ...U......_.F._.
0040  46 10 53 54 41 54 53 20 72 65 7a 75 6c 74 61 74   F.STATS rezultat
0050  3a 20 6c 69 74 65 72 65 3d 31 30 2c 20 63 69 66   : litere=10, cif
0060  72 65 3d 30 2c 20 73 70 61 74 69 69 3d 32 0a      re=0, spatii=2.

0000  00 00 00 00 00 00 00 00 00 00 00 00 08 00 45 00   ..............E.
0010  00 39 e2 ab 40 00 40 06 5a 11 7f 00 00 01 7f 00   .9..@.@.Z.......
0020  00 01 ad e2 1f 90 6b 20 86 cf 6b 68 35 69 80 18   ......k ..kh5i..
0030  02 00 fe 2d 00 00 01 01 08 0a 5f cd 50 61 5f cd   ...-......_.Pa_.
0040  46 10 51 55 49 54 0a                              F.QUIT.

0000  00 00 00 00 00 00 00 00 00 00 00 00 08 00 45 00   ..............E.
0010  00 47 a5 40 40 00 40 06 97 6e 7f 00 00 01 7f 00   .G.@@.@..n......
0020  00 01 1f 90 ad e2 6b 68 35 69 6b 20 86 d4 80 18   ......kh5ik ....
0030  02 00 fe 3b 00 00 01 01 08 0a 5f cd 50 61 5f cd   ...;......_.Pa_.
0040  50 61 43 6f 6e 65 78 69 75 6e 65 20 69 6e 63 68   PaConexiune inch
0050  69 73 61 2e 0a                                    isa..
*/