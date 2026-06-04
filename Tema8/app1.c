/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 8: app1.c
 * Acest program implementeaza procesul P0 din enunt, care comunica cu procesele P1, P2 si P3 folosind semnale si FIFOs.
 * P0 asteapta semnale de la P1 si P2, raspunde la ele, apoi asteapta sa se termine P3 pentru a afisa timpul masurat.
 */
// Spunem compilatorului ca vrem functii POSIX mai noi, de exemplu sigaction,
// sigprocmask, mkfifo si clock_gettime. Trebuie pus inainte de include-uri.
#define _POSIX_C_SOURCE 200809L

#include <errno.h>      // errno si ENOENT, pentru verificarea erorilor
#include <fcntl.h>      // open() si flag-uri ca O_RDWR
#include <signal.h>     // semnale: SIGUSR1, SIGUSR2, SIGABRT, sigaction etc.
#include <stdio.h>      // printf(), perror()
#include <stdlib.h>     // exit(), EXIT_SUCCESS, EXIT_FAILURE
#include <string.h>     // strlen(), memset()
#include <sys/stat.h>   // mkfifo() si drepturi de acces
#include <sys/types.h>  // pid_t, ssize_t si alte tipuri POSIX
#include <time.h>       // clock_gettime() si struct timespec
#include <unistd.h>     // fork(), read(), write(), close(), unlink(), pause()

// FIFO_1 este fisierul special prin care comunica P0 cu P1.
#define FIFO_1 "/tmp/fifo_p0_p1_tema8"

// FIFO_2 este fisierul special prin care comunica P0 cu P2.
#define FIFO_2 "/tmp/fifo_p0_p2_tema8"

// Dimensiunea bufferului folosit cand citim mesaje prin FIFO.
#define BUF_SIZE 128

// Numarul de nanosecunde intr-o secunda, folosit la calculul timpului.
#define NS_IN_SEC 1000000000L

// Numarul de nanosecunde intr-o milisecunda.
#define NS_IN_MS 1000000L

// Numarul de milisecunde intr-o secunda.
#define MS_IN_SEC 1000L

// Un cod de iesire pe Unix este pe 8 biti, deci valoarea maxima este 255.
#define MAX_EXIT_CODE 255

// P0 asteapta doua SIGABRT-uri: unul de la P1 si unul de la P2.
#define NR_SIGABRT_NECESARE 2

// Drepturi pentru FIFO: doar utilizatorul curent poate citi si scrie.
#define FIFO_PERMS 0600

// Descriptorul de fisier pentru FIFO-ul P0-P1. Initial -1 inseamna "nefolosit".
static int fd_fifo1 = -1;

// Descriptorul de fisier pentru FIFO-ul P0-P2.
static int fd_fifo2 = -1;

// Aici memoram PID-ul procesului P3, ca sa ii putem trimite semnal.
static pid_t pid_p3 = -1;

// Variabilele de mai jos sunt modificate in handlere de semnal.
// sig_atomic_t este tipul recomandat pentru asa ceva, fiind accesat atomic
// din punctul de vedere al semnalelor. volatile spune compilatorului sa nu
// optimizeze agresiv citirea lor, pentru ca se pot schimba "pe neasteptate".
static volatile sig_atomic_t primit_usr1 = 0; // devine 1 cand P0 primeste SIGUSR1
static volatile sig_atomic_t primit_usr2 = 0; // devine 1 cand P0 primeste SIGUSR2
static volatile sig_atomic_t primit_abrt = 0; // numara cate SIGABRT-uri a primit P0
static volatile sig_atomic_t opreste_p3 = 0;  // P3 se opreste cand aceasta devine 1
static volatile sig_atomic_t p3_gata = 0;     // devine 1 cand P0 afla ca P3 s-a terminat
static volatile sig_atomic_t cod_p3 = 0;      // aici tinem codul de iesire al lui P3

// Functie ajutatoare pentru erori in P0.
// perror() afiseaza mesajul nostru plus explicatia din errno.
// exit() termina procesul curent cu un cod de eroare.
static void eroare(const char *mesaj)
{
    perror(mesaj);       // afisam cauza erorii
    exit(EXIT_FAILURE);  // iesim din program cu esec
}

// Blocheaza un semnal in procesul curent.
// Am folosit functia asta mai ales in procesele copil.
static void blocheaza_semnal(int semnal)
{
    sigset_t mask; // o multime de semnale, aici va contine un singur semnal

    if (sigemptyset(&mask) != 0) { // pornim cu multimea vida
        perror("sigemptyset");
        _exit(EXIT_FAILURE); // in copil folosim _exit(), nu exit()
    }

    if (sigaddset(&mask, semnal) != 0) { // adaugam semnalul primit ca parametru
        perror("sigaddset");
        _exit(EXIT_FAILURE);
    }

    if (sigprocmask(SIG_BLOCK, &mask, NULL) != 0) { // blocam efectiv semnalul
        perror("sigprocmask");
        _exit(EXIT_FAILURE);
    }
}

// Handlerul lui P0 pentru SIGUSR1, SIGUSR2 si SIGABRT.
// In handler setam doar variabile, ca sa fie simplu si sigur.
static void handler_p0(int sig)
{
    if (sig == SIGUSR1) { // P1 anunta P0 cu SIGUSR1
        primit_usr1 = 1;
    } else if (sig == SIGUSR2) { // P2 anunta P0 cu SIGUSR2
        primit_usr2 = 1;
    } else if (sig == SIGABRT) { // P1 si P2 trimit SIGABRT dupa raspuns
        primit_abrt++;
    }
}

// Handler pentru SIGCHLD in P0.
// SIGCHLD apare cand un copil se termina.
static void handler_sigchld(int sig, siginfo_t *info, void *context)
{
    (void)sig;      // evitam warning, pentru ca nu folosim parametrul
    (void)context;  // la fel si aici

    if (info != NULL && info->si_pid == pid_p3) { // ne intereseaza numai P3
        cod_p3 = info->si_status;                 // codul cu care a iesit P3
        p3_gata = 1;                              // anuntam bucla principala
    }
}

// Handlerul lui P3 pentru SIGABRT.
static void handler_p3(int sig)
{
    if (sig == SIGABRT) { // P0 il opreste pe P3 cu SIGABRT
        opreste_p3 = 1;
    }
}

// Instaleaza handlerele folosite de procesul P0.
static void pune_handlere_p0(void)
{
    struct sigaction act;      // structura pentru SIGUSR1, SIGUSR2 si SIGABRT
    struct sigaction act_chld; // structura separata pentru SIGCHLD

    memset(&act, 0, sizeof(act)); // punem zero in toata structura
    act.sa_handler = handler_p0;  // alegem functia apelata la semnal
    sigemptyset(&act.sa_mask);    // nu blocam semnale extra in handler

    if (sigaction(SIGUSR1, &act, NULL) != 0) { // legam SIGUSR1 de handler_p0
        eroare("sigaction SIGUSR1");
    }

    if (sigaction(SIGUSR2, &act, NULL) != 0) { // legam SIGUSR2 de handler_p0
        eroare("sigaction SIGUSR2");
    }

    if (sigaction(SIGABRT, &act, NULL) != 0) { // legam SIGABRT de handler_p0
        eroare("sigaction SIGABRT");
    }

    memset(&act_chld, 0, sizeof(act_chld));  // initializam si structura pentru SIGCHLD
    act_chld.sa_sigaction = handler_sigchld; // handler cu 3 parametri
    act_chld.sa_flags = SA_SIGINFO;          // cerem informatii suplimentare
    sigemptyset(&act_chld.sa_mask);          // masca vida pentru handler

    if (sigaction(SIGCHLD, &act_chld, NULL) != 0) { // legam SIGCHLD de handlerul lui
        eroare("sigaction SIGCHLD");
    }
}

// Instaleaza handlerul pentru P3.
static void pune_handler_p3(void)
{
    struct sigaction act; // structura pentru setarea unui handler

    memset(&act, 0, sizeof(act)); // stergem valorile vechi
    act.sa_handler = handler_p3;  // cand vine SIGABRT, se apeleaza handler_p3
    sigemptyset(&act.sa_mask);    // nu blocam alte semnale in timpul handlerului

    if (sigaction(SIGABRT, &act, NULL) != 0) { // activam handlerul pentru SIGABRT
        perror("sigaction P3");
        _exit(EXIT_FAILURE);
    }
}

// Creeaza un FIFO cu numele primit.
// unlink() sterge un FIFO ramas de la o rulare anterioara.
// mkfifo() creeaza fisierul special folosit ca pipe cu nume.
static void creeaza_fifo(const char *nume)
{
    if (unlink(nume) != 0 && errno != ENOENT) { // ENOENT inseamna ca fisierul nu exista
        eroare("unlink fifo");
    }

    if (mkfifo(nume, FIFO_PERMS) != 0) { // cream FIFO-ul cu drepturile definite mai sus
        eroare("mkfifo");
    }
}

// Codul executat de procesul P1.
static void proces_p1(void)
{
    int fd;                // descriptorul pentru FIFO_1
    char buffer[BUF_SIZE]; // buffer unde citim mesajul de la P0
    ssize_t n;             // numarul de octeti cititi de read()

    blocheaza_semnal(SIGCHLD); // P1 nu are nevoie sa trateze terminarea copiilor

    fd = open(FIFO_1, O_RDWR); // deschidem FIFO-ul pentru citire si scriere
    if (fd < 0) {              // open() intoarce -1 la eroare
        perror("open fifo P1");
        _exit(EXIT_FAILURE);
    }

    printf("[P1] Trimit SIGUSR1 catre P0\n"); // mesaj de urmarire in consola

    if (kill(getppid(), SIGUSR1) != 0) { // getppid() da PID-ul parintelui, adica P0
        perror("kill SIGUSR1");
        _exit(EXIT_FAILURE);
    }

    n = read(fd, buffer, sizeof(buffer) - 1U); // citim raspunsul lui P0
    if (n < 0) {                               // read() intoarce -1 la eroare
        perror("read P1");
        _exit(EXIT_FAILURE);
    }

    buffer[n] = '\0'; // transformam ce am citit intr-un sir C valid
    printf("[P1] Am citit: %s\n", buffer);

    if (write(fd, "Te salut, P0!", strlen("Te salut, P0!")) < 0) { // trimitem raspuns
        perror("write P1");
        _exit(EXIT_FAILURE);
    }

    printf("[P1] Trimit SIGABRT catre P0\n"); // P1 anunta ca si-a terminat treaba

    if (kill(getppid(), SIGABRT) != 0) { // trimitem SIGABRT catre P0
        perror("kill SIGABRT P1");
        _exit(EXIT_FAILURE);
    }

    close(fd);           // inchidem FIFO-ul in P1
    _exit(EXIT_SUCCESS); // terminam procesul copil cu succes
}

// Codul executat de procesul P2. Este aproape la fel ca P1, dar foloseste FIFO_2.
static void proces_p2(void)
{
    int fd;                // descriptor pentru FIFO_2
    char buffer[BUF_SIZE]; // buffer pentru mesajul primit de la P0
    ssize_t n;             // cati octeti a citit read()

    blocheaza_semnal(SIGCHLD); // P2 nu asteapta copii, deci blocam SIGCHLD

    fd = open(FIFO_2, O_RDWR); // deschidem FIFO-ul P0-P2
    if (fd < 0) {
        perror("open fifo P2");
        _exit(EXIT_FAILURE);
    }

    printf("[P2] Trimit SIGUSR2 catre P0\n"); // P2 il anunta pe P0

    if (kill(getppid(), SIGUSR2) != 0) { // trimitem SIGUSR2 catre P0
        perror("kill SIGUSR2");
        _exit(EXIT_FAILURE);
    }

    n = read(fd, buffer, sizeof(buffer) - 1U); // asteptam mesajul de la P0
    if (n < 0) {
        perror("read P2");
        _exit(EXIT_FAILURE);
    }

    buffer[n] = '\0'; // punem terminatorul de sir
    printf("[P2] Am citit: %s\n", buffer);

    if (write(fd, "Te salut, P0!", strlen("Te salut, P0!")) < 0) { // raspuns catre P0
        perror("write P2");
        _exit(EXIT_FAILURE);
    }

    printf("[P2] Trimit SIGABRT catre P0\n"); // P2 a terminat comunicarea

    if (kill(getppid(), SIGABRT) != 0) { // semnal final catre P0
        perror("kill SIGABRT P2");
        _exit(EXIT_FAILURE);
    }

    close(fd);           // inchidem descriptorul local
    _exit(EXIT_SUCCESS); // iesim din procesul P2
}

// Codul pentru procesul P3.
// P3 masoara timpul dintre pornire si momentul in care primeste SIGABRT de la P0.
static void proces_p3(void)
{
    struct timespec start; // timpul de inceput, cu secunde si nanosecunde
    struct timespec stop;  // timpul de final
    long secunde;          // diferenta de secunde
    long nano;             // diferenta de nanosecunde
    long ms;               // timpul total aproximat in milisecunde

    blocheaza_semnal(SIGCHLD); // P3 nu are copii, deci nu il intereseaza SIGCHLD
    pune_handler_p3();         // P3 trebuie sa reactioneze la SIGABRT

    if (clock_gettime(CLOCK_MONOTONIC, &start) != 0) { // citim timpul de start
        perror("clock_gettime start");
        _exit(EXIT_FAILURE);
    }

    printf("[P3] Pornesc cronometrul\n");

    while (opreste_p3 == 0) { // asteptam pana handlerul pune flag-ul pe 1
        pause();              // pause() doarme pana vine un semnal
    }

    if (clock_gettime(CLOCK_MONOTONIC, &stop) != 0) { // citim timpul de final
        perror("clock_gettime stop");
        _exit(EXIT_FAILURE);
    }

    secunde = stop.tv_sec - start.tv_sec; // scadem partea de secunde
    nano = stop.tv_nsec - start.tv_nsec;  // scadem partea de nanosecunde

    if (nano < 0) { // daca nanosecundele au iesit negative, imprumutam o secunda
        secunde--;
        nano += NS_IN_SEC;
    }

    ms = secunde * MS_IN_SEC + nano / NS_IN_MS; // transformam diferenta in milisecunde
    printf("[P3] Timp aproximativ: %ld ms\n", ms);

    _exit((int)(ms % (MAX_EXIT_CODE + 1))); // codul de exit nu poate depasi 255
}

int main(void)
{
    pid_t pid_p1;          // PID-ul procesului P1
    pid_t pid_p2;          // PID-ul procesului P2
    sigset_t mask;         // masca de semnale pentru P0
    char buffer[BUF_SIZE]; // buffer pentru mesajele citite de P0
    ssize_t n;             // numarul de octeti cititi
    int am_anuntat_p3 = 0; // ca sa nu trimitem SIGABRT de mai multe ori catre P3

    printf("[P0] Start aplicatia 1\n");

    creeaza_fifo(FIFO_1); // pregatim canalul P0-P1
    creeaza_fifo(FIFO_2); // pregatim canalul P0-P2

    fd_fifo1 = open(FIFO_1, O_RDWR); // P0 deschide FIFO-ul pentru P1
    fd_fifo2 = open(FIFO_2, O_RDWR); // P0 deschide FIFO-ul pentru P2

    if (fd_fifo1 < 0 || fd_fifo2 < 0) { // verificam daca macar unul a esuat
        eroare("open fifo P0");
    }

    // P0 blocheaza SIGINT si SIGILL.
    if (sigemptyset(&mask) != 0) { // pornim cu masca vida
        eroare("sigemptyset");
    }

    if (sigaddset(&mask, SIGINT) != 0) { // adaugam Ctrl+C / SIGINT in masca
        eroare("sigaddset SIGINT");
    }

    if (sigaddset(&mask, SIGILL) != 0) { // adaugam SIGILL in masca
        eroare("sigaddset SIGILL");
    }

    if (sigprocmask(SIG_BLOCK, &mask, NULL) != 0) { // aplicam blocarea semnalelor
        eroare("sigprocmask P0");
    }

    pune_handlere_p0(); // P0 isi instaleaza handlerele dupa ce a pregatit semnalele

    pid_p3 = fork();  // fork() creeaza procesul P3
    if (pid_p3 < 0) { // valoare negativa inseamna eroare la fork
        eroare("fork P3");
    }

    if (pid_p3 == 0) { // in copil fork() intoarce 0
        proces_p3();   // copilul executa functia lui P3
    }

    pid_p1 = fork(); // cream procesul P1
    if (pid_p1 < 0) {
        eroare("fork P1");
    }

    if (pid_p1 == 0) { // suntem in P1
        proces_p1();
    }

    pid_p2 = fork(); // cream procesul P2
    if (pid_p2 < 0) {
        eroare("fork P2");
    }

    if (pid_p2 == 0) { // suntem in P2
        proces_p2();
    }

    while (p3_gata == 0) { // P0 ruleaza pana afla prin SIGCHLD ca P3 s-a terminat
        if (primit_usr1 == 1) { // P1 a cerut comunicarea
            printf("[P0] Am primit SIGUSR1, scriu catre P1\n");

            if (write(fd_fifo1, "Te salut, P1", strlen("Te salut, P1")) < 0) { // scriem in FIFO_1
                eroare("write catre P1");
            }

            primit_usr1 = 0; // resetam flag-ul, ca sa nu raspundem de doua ori
        }

        if (primit_usr2 == 1) { // P2 a cerut comunicarea
            printf("[P0] Am primit SIGUSR2, scriu catre P2\n");

            if (write(fd_fifo2, "Te salut, P2", strlen("Te salut, P2")) < 0) { // scriem in FIFO_2
                eroare("write catre P2");
            }

            primit_usr2 = 0; // resetam flag-ul pentru SIGUSR2
        }

        if (primit_abrt >= NR_SIGABRT_NECESARE && am_anuntat_p3 == 0) {
            printf("[P0] Am primit doua SIGABRT-uri\n");

            n = read(fd_fifo1, buffer, sizeof(buffer) - 1U); // citim mesajul final de la P1
            if (n > 0) {                                     // daca s-a citit ceva
                buffer[n] = '\0';                            // punem terminator de sir
                printf("[P0] Mesaj de la P1: %s\n", buffer);
            }

            n = read(fd_fifo2, buffer, sizeof(buffer) - 1U); // citim mesajul final de la P2
            if (n > 0) {
                buffer[n] = '\0'; // punem terminator de sir
                printf("[P0] Mesaj de la P2: %s\n", buffer);
            }

            printf("[P0] Trimit SIGABRT catre P3\n");

            if (kill(pid_p3, SIGABRT) != 0) { // oprim cronometrul lui P3
                eroare("kill catre P3");
            }

            am_anuntat_p3 = 1; // retinem ca P3 a fost deja anuntat
        }

        if (p3_gata == 0) { // daca P3 inca nu a terminat, P0 asteapta un semnal
            pause();        // pause() se trezeste cand vine urmatorul semnal
        }
    }

    printf("[P0] P3 a raportat prin exit code: %d ms\n", (int)cod_p3);
    printf("[P0] La final imi trimit SIGSTOP\n");

    close(fd_fifo1); // inchidem FIFO-ul P0-P1
    close(fd_fifo2); // inchidem FIFO-ul P0-P2
    unlink(FIFO_1);  // stergem fisierul FIFO_1 din /tmp
    unlink(FIFO_2);  // stergem fisierul FIFO_2 din /tmp

    // SIGSTOP opreste procesul si nu poate fi prins sau ignorat.
    kill(getpid(), SIGSTOP); // P0 isi trimite singur semnalul de stop

    return EXIT_SUCCESS; // programul principal s-a terminat cu succes
}
/*
gcc -Wall -Wextra -Wpedantic -g -std=c11 -D_POSIX_C_SOURCE=200809L -pthread app1.c -o app1
./app1
[P0] Start aplicatia 1
[P3] Pornesc cronometrul
[P1] Trimit SIGUSR1 catre P0
[P0] Am primit SIGUSR1, scriu catre P1
[P2] Trimit SIGUSR2 catre P0
[P1] Am citit: Te salut, P1
[P1] Trimit SIGABRT catre P0
[P0] Am primit SIGUSR2, scriu catre P2
[P2] Am citit: Te salut, P2
[P2] Trimit SIGABRT catre P0
[P0] Am primit doua SIGABRT-uri
[P0] Mesaj de la P1: Te salut, P0!
[P0] Mesaj de la P2: Te salut, P0!
[P0] Trimit SIGABRT catre P3
[P3] Timp aproximativ: 0 ms
[P0] P3 a raportat prin exit code: 0 ms
[P0] La final imi trimit SIGSTOP
^Z
[12]+  Stopped                 make run1

clang-tidy app1.c -- -Wall -Wextra -Wpedantic -g -std=c11 -D_POSIX_C_SOURCE=200809L -pthread
8 warnings generated.
Suppressed 8 warnings (8 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well.

Am comentat semnalul de SIGSTOP, pentru ca altfel nu puteam rula valgrind fara sa se blocheze procesul. 

valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./app1
==12956== Memcheck, a memory error detector
==12956== Copyright (C) 2002-2022, and GNU GPL'd, by Julian Seward et al.
==12956== Using Valgrind-3.22.0 and LibVEX; rerun with -h for copyright info
==12956== Command: ./app1
==12956==
[P0] Start aplicatia 1
[P3] Pornesc cronometrul
[P2] Trimit SIGUSR2 catre P0
[P1] Trimit SIGUSR1 catre P0
[P0] Am primit SIGUSR2, scriu catre P2
[P2] Am citit: Te salut, P2
[P2] Trimit SIGABRT catre P0
[P0] Am primit SIGUSR1, scriu catre P1
[P1] Am citit: Te salut, P1
[P1] Trimit SIGABRT catre P0
[P0] Am primit doua SIGABRT-uri
[P0] Mesaj de la P1: Te salut, P0!
[P0] Mesaj de la P2: Te salut, P0!
[P0] Trimit SIGABRT catre P3
==12959==
==12959== HEAP SUMMARY:
==12959==     in use at exit: 0 bytes in 0 blocks
==12959==   total heap usage: 1 allocs, 1 frees, 1,024 bytes allocated
==12959==
==12959== All heap blocks were freed -- no leaks are possible
==12959==
==12959== For lists of detected and suppressed errors, rerun with: -s
==12959== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
[P3] Timp aproximativ: 117 ms
==12958==
==12958== HEAP SUMMARY:
==12958==     in use at exit: 0 bytes in 0 blocks
==12958==   total heap usage: 1 allocs, 1 frees, 1,024 bytes allocated
==12958==
==12958== All heap blocks were freed -- no leaks are possible
==12958==
==12958== For lists of detected and suppressed errors, rerun with: -s
==12958== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
==12957==
==12957== HEAP SUMMARY:
==12957==     in use at exit: 0 bytes in 0 blocks
==12957==   total heap usage: 1 allocs, 1 frees, 1,024 bytes allocated
==12957==
==12957== All heap blocks were freed -- no leaks are possible
==12957==
==12957== For lists of detected and suppressed errors, rerun with: -s
==12957== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
[P0] P3 a raportat prin exit code: 117 ms
[P0] La final imi trimit SIGSTOP
==12956==
==12956== HEAP SUMMARY:
==12956==     in use at exit: 0 bytes in 0 blocks
==12956==   total heap usage: 1 allocs, 1 frees, 1,024 bytes allocated
==12956==
==12956== All heap blocks were freed -- no leaks are possible
==12956==
==12956== For lists of detected and suppressed errors, rerun with: -s
==12956== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
valgrind --tool=helgrind ./app1
==12960== Helgrind, a thread error detector
==12960== Copyright (C) 2007-2017, and GNU GPL'd, by OpenWorks LLP et al.
==12960== Using Valgrind-3.22.0 and LibVEX; rerun with -h for copyright info
==12960== Command: ./app1
==12960==
[P0] Start aplicatia 1
[P3] Pornesc cronometrul
[P2] Trimit SIGUSR2 catre P0
[P0] Am primit SIGUSR2, scriu catre P2
[P2] Am citit: Te salut, P2
[P2] Trimit SIGABRT catre P0
==12963==
==12963== Use --history-level=approx or =none to gain increased speed, at
==12963== the cost of reduced accuracy of conflicting-access information
==12963== For lists of detected and suppressed errors, rerun with: -s
==12963== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
[P1] Trimit SIGUSR1 catre P0
[P0] Am primit SIGUSR1, scriu catre P1
[P1] Am citit: Te salut, P1
[P1] Trimit SIGABRT catre P0
[P0] Am primit doua SIGABRT-uri
==12962==
==12962== Use --history-level=approx or =none to gain increased speed, at
==12962== the cost of reduced accuracy of conflicting-access information
==12962== For lists of detected and suppressed errors, rerun with: -s
==12962== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
[P0] Mesaj de la P1: Te salut, P0!
[P0] Mesaj de la P2: Te salut, P0!
[P0] Trimit SIGABRT catre P3
[P3] Timp aproximativ: 21 ms
==12961==
==12961== Use --history-level=approx or =none to gain increased speed, at
==12961== the cost of reduced accuracy of conflicting-access information
==12961== For lists of detected and suppressed errors, rerun with: -s
==12961== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
[P0] P3 a raportat prin exit code: 21 ms
[P0] La final imi trimit SIGSTOP
==12960==
==12960== Use --history-level=approx or =none to gain increased speed, at
==12960== the cost of reduced accuracy of conflicting-access information
==12960== For lists of detected and suppressed errors, rerun with: -s
==12960== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
*/