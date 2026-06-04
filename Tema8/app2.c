/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 8: app2.c
 * Acest program implementeaza o aplicatie cu trei fire de executie care comunica cu main folosind semnale si pipe-uri. 
 * Firul 3 masoara timpul pana cand main ii trimite SIGABRT. 
 */
// Spunem compilatorului ca vrem functii POSIX, de exemplu sigaction,
// pthread_sigmask, clock_gettime, pipe, read si write.
#define _POSIX_C_SOURCE 200809L

#include <errno.h>    // errno, folosit ca sa afisam erori cu perror()
#include <pthread.h>  // pthread_create(), pthread_kill(), pthread_self() etc.
#include <signal.h>   // semnale: SIGUSR1, SIGUSR2, SIGABRT, SIGFPE, sigaction
#include <stdio.h>    // printf(), perror(), snprintf()
#include <stdlib.h>   // exit(), EXIT_SUCCESS, EXIT_FAILURE
#include <string.h>   // strlen(), memset()
#include <time.h>     // clock_gettime() si struct timespec
#include <unistd.h>   // pipe(), read(), write(), close(), pause()

// Dimensiunea bufferului folosit la citirea mesajelor prin pipe.
#define BUF_SIZE 128

// Numarul de nanosecunde intr-o secunda, folosit la calculul timpului.
#define NS_IN_SEC 1000000000L

// Numarul de nanosecunde intr-o milisecunda.
#define NS_IN_MS 1000000L

// Numarul de milisecunde intr-o secunda.
#define MS_IN_SEC 1000L

// Main asteapta doua SIGABRT-uri: unul de la firul 1 si unul de la firul 2.
#define NR_SIGABRT_NECESARE 2

// Pipe-ul pentru comunicarea dintre main si firul 1.
// pipe1[0] este capatul de citire, iar pipe1[1] este capatul de scriere.
static int pipe1[2];

// Pipe-ul pentru comunicarea dintre main si firul 2.
static int pipe2[2];

// Pipe-ul prin care firul 3 trimite timpul calculat catre main.
static int pipe3[2];

// Identificatorul thread-ului main, ca celelalte fire sa ii poata trimite semnale.
static pthread_t main_thread;

// Identificatorul firului 3, ca main sa ii poata trimite SIGABRT.
static pthread_t fir3;

// Flag-uri pentru semnale.
// Sunt volatile sig_atomic_t deoarece se modifica in handlere de semnal.
static volatile sig_atomic_t primit_usr1 = 0;     // devine 1 cand main primeste SIGUSR1
static volatile sig_atomic_t primit_usr2 = 0;     // devine 1 cand main primeste SIGUSR2
static volatile sig_atomic_t primit_abrt = 0;     // numara cate SIGABRT-uri a primit main
static volatile sig_atomic_t opreste_fir3 = 0;    // firul 3 se opreste cand devine 1
static volatile sig_atomic_t rezultat_gata = 0;   // devine 1 cand firul 3 a trimis timpul

// Functie ajutatoare pentru erorile intoarse de functiile pthread.
// Multe functii pthread intorc codul de eroare direct, nu prin errno.
static void eroare_pthread(int cod, const char *mesaj)
{
    if (cod != 0) {        // daca pthread a intors altceva decat 0, este eroare
        errno = cod;       // punem codul in errno ca perror() sa stie ce sa afiseze
        perror(mesaj);     // afisam mesajul plus cauza
        exit(EXIT_FAILURE); // oprim programul cu esec
    }
}

// Blocheaza un semnal doar pentru firul curent.
// pthread_sigmask() este varianta pentru thread-uri a lui sigprocmask().
static void blocheaza_semnal_fir(int semnal)
{
    sigset_t mask; // multimea de semnale pe care vrem sa le blocam
    int r;         // codul intors de functia pthread

    sigemptyset(&mask);        // pornim cu o multime vida
    sigaddset(&mask, semnal);  // adaugam semnalul primit ca parametru

    r = pthread_sigmask(SIG_BLOCK, &mask, NULL); // blocam semnalul in firul curent
    if (r != 0) {                                // verificam daca a aparut eroare
        errno = r;                               // pregatim errno pentru perror()
        perror("pthread_sigmask");
        pthread_exit((void *)EXIT_FAILURE);      // oprim doar firul curent
    }
}

// Handlerul comun pentru semnalele folosite in aplicatie.
// Ca si la procese, in handler doar modificam flag-uri simple.
static void handler_semnale(int sig)
{
    if (sig == SIGUSR1) { // firul 1 anunta main-ul
        primit_usr1 = 1;
    } else if (sig == SIGUSR2) { // firul 2 anunta main-ul
        primit_usr2 = 1;
    } else if (sig == SIGABRT) { // SIGABRT poate ajunge in main sau in firul 3
        if (pthread_equal(pthread_self(), fir3) != 0) { // verificam daca suntem in firul 3
            opreste_fir3 = 1;                           // firul 3 trebuie sa se opreasca
        } else {
            primit_abrt++; // main numara SIGABRT-urile de la firul 1 si firul 2
        }
    } else if (sig == SIGFPE) { // firul 3 anunta ca a scris rezultatul in pipe3
        rezultat_gata = 1;
    }
}

// Instaleaza handlerele pentru toate semnalele folosite.
static void pune_handlere(void)
{
    struct sigaction act; // structura care descrie handlerul

    memset(&act, 0, sizeof(act));  // initializam structura cu zero
    act.sa_handler = handler_semnale; // alegem functia handler
    sigemptyset(&act.sa_mask);     // nu blocam alte semnale cat ruleaza handlerul

    if (sigaction(SIGUSR1, &act, NULL) != 0) { // SIGUSR1 vine de la firul 1
        perror("sigaction SIGUSR1");
        exit(EXIT_FAILURE);
    }

    if (sigaction(SIGUSR2, &act, NULL) != 0) { // SIGUSR2 vine de la firul 2
        perror("sigaction SIGUSR2");
        exit(EXIT_FAILURE);
    }

    if (sigaction(SIGABRT, &act, NULL) != 0) { // SIGABRT se foloseste ca semnal de final
        perror("sigaction SIGABRT");
        exit(EXIT_FAILURE);
    }

    if (sigaction(SIGFPE, &act, NULL) != 0) { // SIGFPE anunta ca rezultatul este gata
        perror("sigaction SIGFPE");
        exit(EXIT_FAILURE);
    }
}

// Codul executat de firul 1.
static void *cod_fir1(void *arg)
{
    char buffer[BUF_SIZE]; // buffer pentru mesajul primit de la main
    ssize_t n;             // numarul de octeti cititi de read()

    (void)arg;                    // nu folosim argumentul primit de pthread_create()
    blocheaza_semnal_fir(SIGCHLD); // firul 1 nu are nevoie de SIGCHLD

    printf("[Fir 1] Trimit SIGUSR1 catre main\n"); // mesaj de urmarire

    if (pthread_kill(main_thread, SIGUSR1) != 0) { // trimitem SIGUSR1 catre main
        perror("pthread_kill SIGUSR1");
        pthread_exit((void *)EXIT_FAILURE);
    }

    n = read(pipe1[0], buffer, sizeof(buffer) - 1U); // citim mesajul scris de main
    if (n < 0) {                                     // read() intoarce -1 la eroare
        perror("read fir1");
        pthread_exit((void *)EXIT_FAILURE);
    }

    buffer[n] = '\0'; // punem terminator de sir C
    printf("[Fir 1] Am citit: %s\n", buffer);

    if (write(pipe1[1], "Te salut, P0!", strlen("Te salut, P0!")) < 0) { // raspuns catre main
        perror("write fir1");
        pthread_exit((void *)EXIT_FAILURE);
    }

    printf("[Fir 1] Trimit SIGABRT catre main\n"); // anuntam ca firul 1 a terminat

    if (pthread_kill(main_thread, SIGABRT) != 0) { // trimitem SIGABRT catre main
        perror("pthread_kill SIGABRT fir1");
        pthread_exit((void *)EXIT_FAILURE);
    }

    pthread_exit(NULL); // terminam firul fara valoare de retur
}

// Codul executat de firul 2.
static void *cod_fir2(void *arg)
{
    char buffer[BUF_SIZE]; // buffer pentru mesajul de la main
    ssize_t n;             // numarul de octeti cititi

    (void)arg;                    // argument nefolosit
    blocheaza_semnal_fir(SIGCHLD); // firul 2 nu foloseste SIGCHLD

    printf("[Fir 2] Trimit SIGUSR2 catre main\n"); // firul 2 il anunta pe main

    if (pthread_kill(main_thread, SIGUSR2) != 0) { // trimitem SIGUSR2 catre main
        perror("pthread_kill SIGUSR2");
        pthread_exit((void *)EXIT_FAILURE);
    }

    n = read(pipe2[0], buffer, sizeof(buffer) - 1U); // asteptam raspunsul de la main
    if (n < 0) {
        perror("read fir2");
        pthread_exit((void *)EXIT_FAILURE);
    }

    buffer[n] = '\0'; // terminam sirul citit
    printf("[Fir 2] Am citit: %s\n", buffer);

    if (write(pipe2[1], "Te salut, firule main!", strlen("Te salut, firule main!")) < 0) {
        perror("write fir2");
        pthread_exit((void *)EXIT_FAILURE);
    }

    printf("[Fir 2] Trimit SIGABRT catre main\n"); // firul 2 a terminat comunicarea

    if (pthread_kill(main_thread, SIGABRT) != 0) { // semnal final catre main
        perror("pthread_kill SIGABRT fir2");
        pthread_exit((void *)EXIT_FAILURE);
    }

    pthread_exit(NULL); // iesim din fir
}

// Codul executat de firul 3.
// Acest fir masoara timpul pana cand main ii trimite SIGABRT.
static void *cod_fir3(void *arg)
{
    struct timespec start; // momentul de start
    struct timespec stop;  // momentul de final
    long secunde;          // diferenta de secunde
    long nano;             // diferenta de nanosecunde
    long ms;               // rezultatul in milisecunde
    char text[BUF_SIZE];   // aici punem timpul ca text, ca sa il trimitem prin pipe

    (void)arg;                    // nu folosim argumentul primit
    blocheaza_semnal_fir(SIGCHLD); // firul 3 nu are treaba cu SIGCHLD

    if (clock_gettime(CLOCK_MONOTONIC, &start) != 0) { // luam timpul de pornire
        perror("clock_gettime start");
        pthread_exit((void *)EXIT_FAILURE);
    }

    printf("[Fir 3] Pornesc cronometrul\n");

    while (opreste_fir3 == 0) { // asteptam pana handlerul seteaza flag-ul
        pause();                // pause() blocheaza firul pana vine un semnal
    }

    if (clock_gettime(CLOCK_MONOTONIC, &stop) != 0) { // luam timpul de oprire
        perror("clock_gettime stop");
        pthread_exit((void *)EXIT_FAILURE);
    }

    secunde = stop.tv_sec - start.tv_sec; // diferenta intre secundele finale si initiale
    nano = stop.tv_nsec - start.tv_nsec;  // diferenta intre nanosecunde

    if (nano < 0) { // daca nanosecundele sunt negative, imprumutam o secunda
        secunde--;
        nano += NS_IN_SEC;
    }

    ms = secunde * MS_IN_SEC + nano / NS_IN_MS; // convertim rezultatul in milisecunde
    (void)snprintf(text, sizeof(text), "%ld ms", ms); // punem rezultatul in buffer ca text

    if (write(pipe3[1], text, strlen(text)) < 0) { // firul 3 trimite timpul catre main
        perror("write fir3");
        pthread_exit((void *)EXIT_FAILURE);
    }

    printf("[Fir 3] Trimit SIGFPE catre main\n"); // anuntam main-ul ca rezultatul e gata

    if (pthread_kill(main_thread, SIGFPE) != 0) { // SIGFPE este semnalul ales pentru rezultat
        perror("pthread_kill SIGFPE");
        pthread_exit((void *)EXIT_FAILURE);
    }

    pthread_exit(NULL); // firul 3 s-a terminat normal
}

// Creeaza un fir detasat.
// Un fir detached nu mai trebuie asteptat cu pthread_join().
static void creeaza_fir_detached(pthread_t *fir, void *(*functie)(void *))
{
    pthread_attr_t attr; // atributele cu care cream firul
    int r;               // codul intors de functiile pthread

    r = pthread_attr_init(&attr);              // initializam structura de atribute
    eroare_pthread(r, "pthread_attr_init");    // verificam eroarea, daca exista

    r = pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED); // fir detached
    eroare_pthread(r, "pthread_attr_setdetachstate");

    r = pthread_create(fir, &attr, functie, NULL); // pornim firul cu functia primita
    eroare_pthread(r, "pthread_create");

    r = pthread_attr_destroy(&attr); // eliberam structura de atribute
    eroare_pthread(r, "pthread_attr_destroy");
}

int main(void)
{
    pthread_t fir1;          // identificatorul firului 1
    pthread_t fir2;          // identificatorul firului 2
    sigset_t mask;           // masca de semnale pentru main
    char buffer[BUF_SIZE];   // buffer pentru mesajele citite din pipe-uri
    ssize_t n;               // numarul de octeti cititi
    int am_anuntat_fir3 = 0; // ca sa nu trimitem SIGABRT de mai multe ori catre firul 3
    int r;                   // codul intors de functiile pthread

    printf("[Main] Start aplicatia 2\n"); // mesaj de inceput

    main_thread = pthread_self(); // pthread_self() intoarce identificatorul firului curent

    if (pipe(pipe1) != 0) { // cream pipe-ul pentru comunicarea cu firul 1
        perror("pipe1");
        exit(EXIT_FAILURE);
    }

    if (pipe(pipe2) != 0) { // cream pipe-ul pentru comunicarea cu firul 2
        perror("pipe2");
        exit(EXIT_FAILURE);
    }

    if (pipe(pipe3) != 0) { // cream pipe-ul prin care firul 3 trimite timpul
        perror("pipe3");
        exit(EXIT_FAILURE);
    }

    // Main blocheaza SIGINT si SIGILL.
    sigemptyset(&mask);       // pornim cu masca vida
    sigaddset(&mask, SIGINT); // adaugam SIGINT, adica semnalul de la Ctrl+C
    sigaddset(&mask, SIGILL); // adaugam SIGILL in masca
    r = pthread_sigmask(SIG_BLOCK, &mask, NULL); // aplicam masca in firul main
    eroare_pthread(r, "pthread_sigmask main");

    pune_handlere(); // instalam handlerele pentru semnalele folosite

    creeaza_fir_detached(&fir3, cod_fir3); // pornim firul 3, care cronometreaza
    creeaza_fir_detached(&fir1, cod_fir1); // pornim firul 1
    creeaza_fir_detached(&fir2, cod_fir2); // pornim firul 2

    while (rezultat_gata == 0) { // main asteapta pana firul 3 trimite timpul
        if (primit_usr1 == 1) { // firul 1 a trimis SIGUSR1
            printf("[Main] Am primit SIGUSR1, scriu catre Fir 1\n");

            if (write(pipe1[1], "Te salut, Fir 1", strlen("Te salut, Fir 1")) < 0) {
                perror("write main fir1");
                exit(EXIT_FAILURE);
            }

            primit_usr1 = 0; // resetam flag-ul dupa ce am raspuns
        }

        if (primit_usr2 == 1) { // firul 2 a trimis SIGUSR2
            printf("[Main] Am primit SIGUSR2, scriu catre Fir 2\n");

            if (write(pipe2[1], "Te salut, Fir 2", strlen("Te salut, Fir 2")) < 0) {
                perror("write main fir2");
                exit(EXIT_FAILURE);
            }

            primit_usr2 = 0; // resetam flag-ul dupa raspuns
        }

        if (primit_abrt >= NR_SIGABRT_NECESARE && am_anuntat_fir3 == 0) {
            printf("[Main] Am primit doua SIGABRT-uri\n");

            n = read(pipe1[0], buffer, sizeof(buffer) - 1U); // citim raspunsul final de la firul 1
            if (n > 0) {                                     // daca s-a citit ceva
                buffer[n] = '\0';                            // punem terminator de sir
                printf("[Main] Mesaj de la Fir 1: %s\n", buffer);
            }

            n = read(pipe2[0], buffer, sizeof(buffer) - 1U); // citim raspunsul final de la firul 2
            if (n > 0) {
                buffer[n] = '\0'; // punem terminator de sir
                printf("[Main] Mesaj de la Fir 2: %s\n", buffer);
            }

            printf("[Main] Trimit SIGABRT catre Fir 3\n");
            r = pthread_kill(fir3, SIGABRT); // oprim cronometrul firului 3
            eroare_pthread(r, "pthread_kill fir3");

            am_anuntat_fir3 = 1; // retinem ca firul 3 a fost anuntat
        }

        if (rezultat_gata == 0) { // daca rezultatul nu e gata, asteptam un semnal
            pause();              // main se trezeste la urmatorul semnal primit
        }
    }

    n = read(pipe3[0], buffer, sizeof(buffer) - 1U); // citim timpul trimis de firul 3
    if (n < 0) {                                     // verificam eroarea de citire
        perror("read pipe3");
        exit(EXIT_FAILURE);
    }

    buffer[n] = '\0'; // facem sirul valid pentru printf()

    printf("[Main] Timp primit de la Fir 3: %s\n", buffer);
    printf("[Main] La final imi trimit SIGSTOP\n");

    close(pipe1[0]); // inchidem capatul de citire al pipe-ului 1
    close(pipe1[1]); // inchidem capatul de scriere al pipe-ului 1
    close(pipe2[0]); // inchidem capatul de citire al pipe-ului 2
    close(pipe2[1]); // inchidem capatul de scriere al pipe-ului 2
    close(pipe3[0]); // inchidem capatul de citire al pipe-ului 3
    close(pipe3[1]); // inchidem capatul de scriere al pipe-ului 3

    // SIGSTOP opreste procesul si nu poate fi prins sau ignorat.
    pthread_kill(main_thread, SIGSTOP); // firul main isi trimite singur semnalul de stop


    return EXIT_SUCCESS; // programul s-a terminat cu succes
}
/*
gcc -Wall -Wextra -Wpedantic -g -std=c11 -D_POSIX_C_SOURCE=200809L -pthread app2.c -o app2
./app2
[Main] Start aplicatia 2
[Fir 3] Pornesc cronometrul
[Fir 1] Trimit SIGUSR1 catre main
[Main] Am primit SIGUSR1, scriu catre Fir 1
[Fir 2] Trimit SIGUSR2 catre main
[Fir 1] Am citit: Te salut, Fir 1
[Fir 1] Trimit SIGABRT catre main
[Main] Am primit SIGUSR2, scriu catre Fir 2
[Fir 2] Am citit: Te salut, Fir 2
[Fir 2] Trimit SIGABRT catre main
[Main] Am primit doua SIGABRT-uri
[Main] Mesaj de la Fir 1: Te salut, P0!
[Main] Mesaj de la Fir 2: Te salut, firule main!
[Main] Trimit SIGABRT catre Fir 3
[Fir 3] Trimit SIGFPE catre main
[Main] Timp primit de la Fir 3: 0 ms
[Main] La final imi trimit SIGSTOP
^Z
[14]+  Stopped                 make run2

clang-tidy app2.c -- -Wall -Wextra -Wpedantic -g -std=c11 -D_POSIX_C_SOURCE=200809L -pthread
9 warnings generated.
Suppressed 9 warnings (9 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well.

Am comentat semnalul de SIGSTOP, pentru ca altfel nu puteam rula valgrind fara sa se blocheze thread-ul main.

valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./app2
==13063== Memcheck, a memory error detector
==13063== Copyright (C) 2002-2022, and GNU GPL'd, by Julian Seward et al.
==13063== Using Valgrind-3.22.0 and LibVEX; rerun with -h for copyright info
==13063== Command: ./app2
==13063==
[Main] Start aplicatia 2
[Fir 3] Pornesc cronometrul
[Fir 2] Trimit SIGUSR2 catre main
[Fir 1] Trimit SIGUSR1 catre main
[Main] Am primit SIGUSR1, scriu catre Fir 1
[Main] Am primit SIGUSR2, scriu catre Fir 2
[Fir 1] Am citit: Te salut, Fir 1
[Fir 1] Trimit SIGABRT catre main
[Fir 2] Am citit: Te salut, Fir 2
[Fir 2] Trimit SIGABRT catre main
[Main] Am primit doua SIGABRT-uri
[Main] Mesaj de la Fir 1: Te salut, P0!
[Main] Mesaj de la Fir 2: Te salut, firule main!
[Main] Trimit SIGABRT catre Fir 3
[Fir 3] Trimit SIGFPE catre main
[Main] Timp primit de la Fir 3: 68 ms
[Main] La final imi trimit SIGSTOP
==13063==
==13063== HEAP SUMMARY:
==13063==     in use at exit: 0 bytes in 0 blocks
==13063==   total heap usage: 11 allocs, 11 frees, 6,110 bytes allocated
==13063==
==13063== All heap blocks were freed -- no leaks are possible
==13063==
==13063== For lists of detected and suppressed errors, rerun with: -s
==13063== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
valgrind --tool=helgrind ./app2
==13067== Helgrind, a thread error detector
==13067== Copyright (C) 2007-2017, and GNU GPL'd, by OpenWorks LLP et al.
==13067== Using Valgrind-3.22.0 and LibVEX; rerun with -h for copyright info
==13067== Command: ./app2
==13067==
[Main] Start aplicatia 2
[Fir 3] Pornesc cronometrul
[Fir 2] Trimit SIGUSR2 catre main
[Fir 1] Trimit SIGUSR1 catre main
[Main] Am primit SIGUSR2, scriu catre Fir 2
[Fir 2] Am citit: Te salut, Fir 2
[Fir 2] Trimit SIGABRT catre main
[Main] Am primit SIGUSR1, scriu catre Fir 1
[Fir 1] Am citit: Te salut, Fir 1
[Fir 1] Trimit SIGABRT catre main
[Main] Am primit doua SIGABRT-uri
[Main] Mesaj de la Fir 1: Te salut, P0!
[Main] Mesaj de la Fir 2: Te salut, firule main!
[Main] Trimit SIGABRT catre Fir 3
[Fir 3] Trimit SIGFPE catre main
[Main] Timp primit de la Fir 3: 37 ms
[Main] La final imi trimit SIGSTOP
==13067==
==13067== Use --history-level=approx or =none to gain increased speed, at
==13067== the cost of reduced accuracy of conflicting-access information
==13067== For lists of detected and suppressed errors, rerun with: -s
==13067== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 670 from 180)
*/