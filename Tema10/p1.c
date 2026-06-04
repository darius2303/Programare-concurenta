/**
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 10: p1
 * Programul citeste din mai multe surse folosind select() si scrie totul intr-un fisier de iesire.
 * Sursele sunt:
 *  1. socket INET TCP
 *  2. socket UNIX local
 *  3. pipe anonim
 *  4. FIFO / pipe cu nume
 *  5. fisier text
 */
#define _XOPEN_SOURCE 700 // Pentru a avea definita struct option in getopt.h.

#include <arpa/inet.h>   // htonl() si htons() pentru conversii in ordinea de bytes de retea.
#include <errno.h>       // errno, EINTR, EAGAIN, EWOULDBLOCK si EEXIST pentru verificarea erorilor.
#include <fcntl.h>       // fcntl(), open(), O_NONBLOCK, O_RDONLY si O_WRONLY.
#include <getopt.h>      // getopt_long() si struct option pentru argumentele din linia de comanda.
#include <netinet/in.h>  // struct sockaddr_in si INADDR_ANY pentru socket-uri IPv4.
#include <signal.h>      // sigaction(), SIGINT si sig_atomic_t pentru oprirea cu Ctrl+C.
#include <stdint.h>      // uint16_t pentru conversia portului.
#include <stdio.h>       // printf(), fprintf(), perror(), fopen(), fclose(), snprintf(), fwrite(), fflush(), fputc().
#include <stdlib.h>      // EXIT_SUCCESS, EXIT_FAILURE si atoi().
#include <string.h>      // memset() si strncpy().
#include <sys/select.h>  // select(), fd_set, FD_SET, FD_CLR, FD_ZERO si FD_ISSET.
#include <sys/socket.h>  // socket(), bind(), listen(), accept() si setsockopt().
#include <sys/stat.h>    // mkfifo() si permisiuni pentru FIFO.
#include <sys/types.h>   // pid_t si alte tipuri de sistem folosite de apelurile POSIX.
#include <sys/un.h>      // struct sockaddr_un pentru socket-uri UNIX locale.
#include <sys/wait.h>    // waitpid() si WNOHANG pentru curatarea proceselor copil.
#include <unistd.h>      // pipe(), fork(), read(), write(), close(), sleep(), unlink(), _exit().

#define BUFFER_SIZE 1024  // Marimea bufferului temporar folosit la citire.
#define DEFAULT_PORT 9090 // Portul TCP implicit pentru socket-ul INET.
#define MAX_CLIENTS FD_SETSIZE // Numarul maxim de descriptori pe care ii poate urmari select().
#define DEFAULT_UNIX_PATH "/tmp/tema10_unix_socket" // Calea implicita pentru socket-ul UNIX.
#define DEFAULT_FIFO_PATH "/tmp/tema10_fifo" // Calea implicita pentru FIFO.
#define DEFAULT_INPUT_PATH "input.txt" // Fisierul text implicit.
#define PIPE_WRITE_COUNT 3 // Cate mesaje scrie copilul in pipe-ul anonim.
#define PIPE_SLEEP_SECONDS 1 // Pauza dintre mesajele scrise de copil in pipe.
#define LISTEN_BACKLOG 10 // Marimea cozii de asteptare pentru listen().

// running este schimbat de handlerul de semnal cand utilizatorul apasa Ctrl+C.
static volatile sig_atomic_t running = 1;

// handle_sigint prinde Ctrl+C si spune buclei principale sa se opreasca.
static void handle_sigint(int signum)
{
    (void)signum;
    running = 0;
}

// usage afiseaza cum trebuie pornit programul cand argumentele sunt gresite.
static void usage(const char *program)
{
    fprintf(stderr,
            "Utilizare: %s -p output.txt [-i input.txt] [-P port] [-u unix_path] [-f fifo_path]\n",
            program);
}

// make_nonblocking schimba un descriptor ca read/accept sa nu blocheze tot programul.
static int make_nonblocking(int fd)
{
    // flags pastreaza vechile flaguri, ca sa adaugam doar O_NONBLOCK.
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) {
        perror("fcntl F_GETFL");
        return -1;
    }

    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
        perror("fcntl F_SETFL");
        return -1;
    }

    return 0;
}

// create_inet_server creeaza, leaga si porneste socket-ul server TCP.
static int create_inet_server(int port)
{
    // server_fd este socket-ul TCP care asculta clientii INET.
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1) {
        perror("socket INET");
        return -1;
    }

    // reuse permite refolosirea portului mai repede dupa restartarea programului.
    int reuse = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) == -1) {
        perror("setsockopt");
        close(server_fd);
        return -1;
    }

    // addr contine IP-ul 0.0.0.0 si portul pe care asculta serverul.
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((uint16_t)port);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("bind INET");
        close(server_fd);
        return -1;
    }

    if (listen(server_fd, LISTEN_BACKLOG) == -1) {
        perror("listen INET");
        close(server_fd);
        return -1;
    }

    if (make_nonblocking(server_fd) == -1) {
        close(server_fd);
        return -1;
    }

    return server_fd;
}

// create_unix_server creeaza, leaga si porneste serverul pe socket UNIX local.
static int create_unix_server(const char *path)
{
    // server_fd este socket-ul UNIX local care asculta conexiuni.
    int server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_fd == -1) {
        perror("socket UNIX");
        return -1;
    }

    unlink(path);

    // addr contine calea fisierului socket folosit de clientii locali.
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, path, sizeof(addr.sun_path) - 1);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("bind UNIX");
        close(server_fd);
        return -1;
    }

    if (listen(server_fd, LISTEN_BACKLOG) == -1) {
        perror("listen UNIX");
        close(server_fd);
        return -1;
    }

    if (make_nonblocking(server_fd) == -1) {
        close(server_fd);
        return -1;
    }

    return server_fd;
}

// create_pipe_with_child creeaza un pipe anonim si un proces copil care scrie in el.
static int create_pipe_with_child(void)
{
    // pipe_fds[0] este capatul de citire, pipe_fds[1] este capatul de scriere.
    int pipe_fds[2];
    if (pipe(pipe_fds) == -1) {
        perror("pipe");
        return -1;
    }

    // pid ne spune daca suntem in parinte sau in copil dupa fork().
    pid_t pid = fork();
    if (pid == -1) {
        perror("fork");
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        return -1;
    }

    if (pid == 0) {
        close(pipe_fds[0]);

        for (int i = 1; i <= PIPE_WRITE_COUNT; i++) {
            // message este textul generat de copil pentru pipe-ul anonim.
            char message[BUFFER_SIZE];
            int written = snprintf(message, sizeof(message),
                                   "mesaj %d venit din pipe anonim\n", i);
            if (written > 0) {
                ssize_t ignored = write(pipe_fds[1], message, (size_t)written);
                (void)ignored;
            }
            sleep(PIPE_SLEEP_SECONDS);
        }

        close(pipe_fds[1]);
        _exit(EXIT_SUCCESS);
    }

    close(pipe_fds[1]);
    if (make_nonblocking(pipe_fds[0]) == -1) {
        close(pipe_fds[0]);
        return -1;
    }

    return pipe_fds[0];
}

// open_fifo_for_read creeaza/deschide FIFO-ul si tine deschis un writer fals.
static int open_fifo_for_read(const char *path, int *dummy_write_fd)
{
    // mkfifo creeaza FIFO-ul daca acesta nu exista deja.
    if (mkfifo(path, 0666) == -1 && errno != EEXIST) {
        perror("mkfifo");
        return -1;
    }

    // read_fd este descriptorul urmarit de select() pentru date din FIFO.
    int read_fd = open(path, O_RDONLY | O_NONBLOCK);
    if (read_fd == -1) {
        perror("open FIFO read");
        return -1;
    }

    // Tinem deschis si un capat de scriere ca sa nu primim EOF imediat
    // cand nu exista niciun writer extern conectat la FIFO.
    *dummy_write_fd = open(path, O_WRONLY | O_NONBLOCK);
    if (*dummy_write_fd == -1) {
        perror("open FIFO dummy write");
        close(read_fd);
        return -1;
    }

    return read_fd;
}

// write_with_source scrie un mesaj primit in fisierul de iesire cu eticheta sursei.
static void write_with_source(FILE *out, const char *source, const char *data, ssize_t length)
{
    // Aici scriem datele in fisier si punem numele sursei in fata.
    if (length <= 0) {
        return;
    }

    fprintf(out, "[%s] ", source);
    fwrite(data, 1, (size_t)length, out);

    if (data[length - 1] != '\n') {
        fputc('\n', out);
    }

    fflush(out);
}

// add_fd adauga un descriptor in setul pentru select() si actualizeaza maximul.
static void add_fd(fd_set *master, int fd, int *max_fd)
{
    // master este setul principal folosit de select(); max_fd trebuie sa ramana cel mai mare fd.
    FD_SET(fd, master);
    if (fd > *max_fd) {
        *max_fd = fd;
    }
}

// remove_fd scoate un descriptor din setul pentru select() si il inchide.
static void remove_fd(fd_set *master, int fd)
{
    // Cand o sursa s-a terminat sau are eroare, o scoatem si o inchidem.
    FD_CLR(fd, master);
    close(fd);
}

// main pregateste toate sursele, asteapta cu select() si scrie totul intr-un fisier.
int main(int argc, char **argv)
{
    // output_path este obligatoriu si spune unde se adauga toate datele colectate.
    const char *output_path = NULL;
    // input_path este sursa de tip fisier text normal.
    const char *input_path = DEFAULT_INPUT_PATH;
    // unix_path este calea fisierului pentru socket-ul local.
    const char *unix_path = DEFAULT_UNIX_PATH;
    // fifo_path este calea catre FIFO.
    const char *fifo_path = DEFAULT_FIFO_PATH;
    // port este portul TCP pentru clientii INET.
    int port = DEFAULT_PORT;

    // long_options contine variantele lungi ale argumentelor din linia de comanda.
    static struct option long_options[] = {
        {"path", required_argument, NULL, 'p'},
        {"input", required_argument, NULL, 'i'},
        {"port", required_argument, NULL, 'P'},
        {"unix", required_argument, NULL, 'u'},
        {"fifo", required_argument, NULL, 'f'},
        {NULL, 0, NULL, 0}
    };

    // option pastreaza fiecare optiune intoarsa de getopt_long().
    int option;
    while ((option = getopt_long(argc, argv, "p:i:P:u:f:", long_options, NULL)) != -1) {
        switch (option) {
            case 'p':
                output_path = optarg;
                break;
            case 'i':
                input_path = optarg;
                break;
            case 'P':
                port = atoi(optarg);
                break;
            case 'u':
                unix_path = optarg;
                break;
            case 'f':
                fifo_path = optarg;
                break;
            default:
                usage(argv[0]);
                return EXIT_FAILURE;
        }
    }

    if (output_path == NULL) {
        usage(argv[0]);
        return EXIT_FAILURE;
    }

    // sa configureaza handlerul SIGINT folosit pentru oprire curata.
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_sigint;
    sigaction(SIGINT, &sa, NULL);

    // out este fisierul de iesire unde fiecare sursa scrie cu o eticheta.
    FILE *out = fopen(output_path, "a");
    if (out == NULL) {
        perror("fopen output");
        return EXIT_FAILURE;
    }

    // inet_server_fd accepta clienti TCP.
    int inet_server_fd = create_inet_server(port);
    // unix_server_fd accepta clienti pe socket UNIX local.
    int unix_server_fd = create_unix_server(unix_path);
    // pipe_fd este capatul de citire al pipe-ului anonim din copil.
    int pipe_fd = create_pipe_with_child();
    // fifo_dummy_write_fd tine FIFO-ul deschis ca select() sa nu vada EOF imediat.
    int fifo_dummy_write_fd = -1;
    // fifo_fd este capatul de citire al FIFO-ului.
    int fifo_fd = open_fifo_for_read(fifo_path, &fifo_dummy_write_fd);
    // file_fd este descriptorul pentru fisierul text de intrare.
    int file_fd = open(input_path, O_RDONLY | O_NONBLOCK);

    if (inet_server_fd == -1 || unix_server_fd == -1 || pipe_fd == -1 || fifo_fd == -1) {
        fclose(out);
        return EXIT_FAILURE;
    }

    if (file_fd == -1) {
        perror("open input file");
        fprintf(stderr, "Fisierul text nu a putut fi deschis, dar restul surselor raman active.\n");
    }

    // master contine toti descriptorii urmariti in prezent de select().
    fd_set master;
    FD_ZERO(&master);
    // max_fd este necesar deoarece select() primeste cel mai mare fd plus unu.
    int max_fd = -1;

    add_fd(&master, inet_server_fd, &max_fd);
    add_fd(&master, unix_server_fd, &max_fd);
    add_fd(&master, pipe_fd, &max_fd);
    add_fd(&master, fifo_fd, &max_fd);
    if (file_fd != -1) {
        add_fd(&master, file_fd, &max_fd);
    }

    printf("Problema 1 pornita. INET port=%d, UNIX=%s, FIFO=%s\n", port, unix_path, fifo_path);
    printf("Datele sunt salvate in: %s\n", output_path);
    printf("Oprire: Ctrl+C\n");

    while (running) {
        // read_fds este o copie deoarece select() modifica setul primit.
        fd_set read_fds = master;
        // ready este numarul descriptorilor care au ceva de citit.
        int ready = select(max_fd + 1, &read_fds, NULL, NULL, NULL);
        if (ready == -1) {
            if (errno == EINTR) {
                continue;
            }
            perror("select");
            break;
        }

        for (int fd = 0; fd <= max_fd; fd++) {
            if (!FD_ISSET(fd, &read_fds)) {
                continue;
            }

            if (fd == inet_server_fd) {
                // Client TCP nou, deci il acceptam si il adaugam in select().
                int client_fd = accept(inet_server_fd, NULL, NULL);
                if (client_fd != -1) {
                    make_nonblocking(client_fd);
                    add_fd(&master, client_fd, &max_fd);
                    printf("Client INET conectat: fd=%d\n", client_fd);
                }
            } else if (fd == unix_server_fd) {
                // Client nou pe socket UNIX, tratat la fel ca un client TCP.
                int client_fd = accept(unix_server_fd, NULL, NULL);
                if (client_fd != -1) {
                    make_nonblocking(client_fd);
                    add_fd(&master, client_fd, &max_fd);
                    printf("Client UNIX conectat: fd=%d\n", client_fd);
                }
            } else {
                // buffer pastreaza octetii cititi din sursa curenta gata de citire.
                char buffer[BUFFER_SIZE];
                // bytes_read spune daca am primit date, EOF sau o eroare.
                ssize_t bytes_read = read(fd, buffer, sizeof(buffer));

                if (bytes_read > 0) {
                    if (fd == pipe_fd) {
                        write_with_source(out, "PIPE_ANONIM", buffer, bytes_read);
                    } else if (fd == fifo_fd) {
                        write_with_source(out, "FIFO", buffer, bytes_read);
                    } else if (fd == file_fd) {
                        write_with_source(out, "FISIER_TEXT", buffer, bytes_read);
                    } else {
                        write_with_source(out, "SOCKET", buffer, bytes_read);
                    }
                } else if (bytes_read == 0) {
                    if (fd == file_fd || fd == pipe_fd) {
                        remove_fd(&master, fd);
                        if (fd == file_fd) {
                            file_fd = -1;
                        }
                        if (fd == pipe_fd) {
                            pipe_fd = -1;
                        }
                    } else if (fd != fifo_fd) {
                        remove_fd(&master, fd);
                    }
                } else if (errno != EAGAIN && errno != EWOULDBLOCK) {
                    perror("read");
                    remove_fd(&master, fd);
                }
            }
        }
    }

    printf("\nSe inchide aplicatia...\n");

    for (int fd = 0; fd <= max_fd; fd++) {
        if (FD_ISSET(fd, &master)) {
            close(fd);
        }
    }

    if (fifo_dummy_write_fd != -1) {
        close(fifo_dummy_write_fd);
    }

    unlink(unix_path);
    fclose(out);

    while (waitpid(-1, NULL, WNOHANG) > 0) {
    }

    return EXIT_SUCCESS;
}
/*
gcc -Wall -Wextra -Wpedantic -g -std=c11 -D_XOPEN_SOURCE=700 -pthread -lrt -o p1 p1.c
gcc -Wall -Wextra -Wpedantic -g -std=c11 -D_XOPEN_SOURCE=700 -pthread -lrt -o p1_inet_sender p1_inet_sender.c
gcc -Wall -Wextra -Wpedantic -g -std=c11 -D_XOPEN_SOURCE=700 -pthread -lrt -o p1_unix_sender p1_unix_sender.c
gcc -Wall -Wextra -Wpedantic -g -std=c11 -D_XOPEN_SOURCE=700 -pthread -lrt -o p1_fifo_writer p1_fifo_writer.c

./p1 -p output.txt -i input.txt
Problema 1 pornita. INET port=9090, UNIX=/tmp/tema10_unix_socket, FIFO=/tmp/tema10_fifo
Datele sunt salvate in: output.txt
Oprire: Ctrl+C
Client INET conectat: fd=6
Client UNIX conectat: fd=6
Client INET conectat: fd=6
Client UNIX conectat: fd=6
^C
Se inchide aplicatia...

./p1_inet_sender "mesaj din INET"

./p1_unix_sender "mesaj din UNIX"

./p1_fifo_writer "mesaj din FIFO"

cat output.txt 
[SOCKET] mesaj din INET
[SOCKET] mesaj din UNIX
[FIFO] mesaj din FIFO

clang-tidy p1.c -- -Wall -Wextra -Wpedantic -g -std=c11 -D_XOPEN_SOURCE=700 -pthread -lrt
1 warning generated.
Suppressed 1 warnings (1 with check filters).
clang-tidy p1_inet_sender.c -- -Wall -Wextra -Wpedantic -g -std=c11 -D_XOPEN_SOURCE=700 -pthread -lrt
clang-tidy p1_unix_sender.c -- -Wall -Wextra -Wpedantic -g -std=c11 -D_XOPEN_SOURCE=700 -pthread -lrt
clang-tidy p1_fifo_writer.c -- -Wall -Wextra -Wpedantic -g -std=c11 -D_XOPEN_SOURCE=700 -pthread -lrt

valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./p1
==16505== Memcheck, a memory error detector
==16505== Copyright (C) 2002-2022, and GNU GPL'd, by Julian Seward et al.
==16505== Using Valgrind-3.22.0 and LibVEX; rerun with -h for copyright info
==16505== Command: ./p1
==16505==
Utilizare: ./p1 -p output.txt [-i input.txt] [-P port] [-u unix_path] [-f fifo_path]
==16505==
==16505== HEAP SUMMARY:
==16505==     in use at exit: 0 bytes in 0 blocks
==16505==   total heap usage: 0 allocs, 0 frees, 0 bytes allocated
==16505==
==16505== All heap blocks were freed -- no leaks are possible
==16505==
==16505== For lists of detected and suppressed errors, rerun with: -s
==16505== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)

valgrind --tool=helgrind ./p1
==16517== Helgrind, a thread error detector
==16517== Copyright (C) 2007-2017, and GNU GPL'd, by OpenWorks LLP et al.
==16517== Using Valgrind-3.22.0 and LibVEX; rerun with -h for copyright info
==16517== Command: ./p1
==16517==
Utilizare: ./p1 -p output.txt [-i input.txt] [-P port] [-u unix_path] [-f fifo_path]
==16517==
==16517== Use --history-level=approx or =none to gain increased speed, at
==16517== the cost of reduced accuracy of conflicting-access information
==16517== For lists of detected and suppressed errors, rerun with: -s
==16517== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
*/