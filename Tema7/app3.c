/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 7: app3.c
 * token-ring cu pipe-uri anonime si cate un lant secundar
 * de m procese pentru fiecare proces principal din ring.
 *
 * Programul primeste:
 *   -p / --processes pentru numarul de procese principale
 *   -c / --chain pentru numarul de procese din lantul fiecarui proces principal
 */
#define _POSIX_C_SOURCE 200809L // activeaza functii POSIX folosite in tema, cum ar fi pipe, fork si waitpid

#include <errno.h> // errno
#include <getopt.h> // getopt_long, struct option
#include <limits.h> // INT_MAX
#include <stdio.h> // printf, fprintf, perror, snprintf
#include <stdlib.h> // calloc, free, strtol, EXIT_SUCCESS, EXIT_FAILURE
#include <string.h> // strlen
#include <sys/wait.h> // waitpid
#include <unistd.h> // pipe, fork, read, write, close, getpid, getppid


#define PIPE_READ 0 // capatul de citire al pipe-ului
#define PIPE_WRITE 1 // capatul de scriere al pipe-ului
#define FIRST_CHILD_PROCESS 2 // primul proces copil este P2, P1 ramane procesul parinte
#define MESSAGE_SIZE 256 // dimensiunea mesajelor trimise prin pipe
#define DECIMAL_BASE 10 // baza folosita de strtol la conversia argumentelor

// functie care transforma un string intr-un int pozitiv
// returneaza EXIT_SUCCESS daca valoarea este valida, altfel EXIT_FAILURE
int parse_positive_int(const char *text, int *value)
{
    char *end = NULL; // pointer folosit de strtol pentru a marca sfarsitul numarului parsabil
    long number; // variabila in care stocam rezultatul parsarii

    // verificam daca argumentele sunt valide
    if (text == NULL || value == NULL) {
        return EXIT_FAILURE;
    }

    errno = 0; // resetam errno inainte de apelul la strtol pentru a putea detecta erorile de parsare
    number = strtol(text, &end, DECIMAL_BASE); // convertim textul in long folosind baza 10

    // verificam daca parsarea a avut succes
    if (errno != 0 || end == text || *end != '\0' || number <= 0 || number > INT_MAX) {
        return EXIT_FAILURE;
    }

    *value = (int)number; // stocam rezultatul parsarii in variabila indicata de pointer
    return EXIT_SUCCESS;
}

// functie care afiseaza modul corect de rulare al programului
void usage(const char *program)
{
    if (fprintf(stderr, "Utilizare: %s -p N -c M\n", program) < 0) {
        perror("fprintf");
    }

    if (fprintf(stderr, "          %s --processes N --chain M\n", program) < 0) {
        perror("fprintf");
    }
}

// functie care parseaza argumentele primite din linia de comanda
// folosim getopt_long pentru a accepta atat optiunile scurte, cat si optiunile lungi
int parse_arguments(int argc, char *argv[], int *processes, int *chain)
{
    int option; // variabila in care getopt_long stocheaza optiunea curenta
    int option_index = 0; // index folosit de getopt_long pentru a marca pozitia in vectorul de optiuni lungi

    // lista de optiuni lungi acceptate de program
    // --processes este echivalent cu -p
    // --chain este echivalent cu -c
    static struct option long_options[] = {
        {"processes", required_argument, NULL, 'p'},
        {"chain", required_argument, NULL, 'c'},
        {NULL, 0, NULL, 0}
    };

    // verificam daca pointerii pentru numarul de procese si pentru lungimea lantului sunt valizi
    if (processes == NULL || chain == NULL) {
        return EXIT_FAILURE;
    }

    *processes = 0; // initializam numarul de procese cu 0 pentru a detecta daca a fost setat
    *chain = 0; // initializam numarul de procese din lant cu 0 pentru a detecta daca a fost setat

    // resetam optind pentru cazul in care functia ar fi apelata de mai multe ori
    optind = 1;

    // parsam optiunile din linia de comanda folosind getopt_long
    // p: inseamna ca optiunea -p are nevoie de argument
    // c: inseamna ca optiunea -c are nevoie de argument
    while ((option = getopt_long(argc, argv, "p:c:", long_options, &option_index)) != -1) {
        // verificam ce optiune a fost parsata si o procesam corespunzator
        switch (option) {
        // daca optiunea este -p sau --processes, incercam sa convertim argumentul intr-un int pozitiv
        case 'p':
            if (parse_positive_int(optarg, processes) != EXIT_SUCCESS) {
                return EXIT_FAILURE;
            }
            break;

        // daca optiunea este -c sau --chain, incercam sa convertim argumentul intr-un int pozitiv
        case 'c':
            if (parse_positive_int(optarg, chain) != EXIT_SUCCESS) {
                return EXIT_FAILURE;
            }
            break;

        // daca optiunea nu este recunoscuta, returnam eroare
        default:
            return EXIT_FAILURE;
        }
    }

    // verificam daca au fost primite ambele valori, adica si numarul de procese, si numarul de procese din lant
    if (*processes <= 0 || *chain <= 0) {
        return EXIT_FAILURE;
    }

    // daca dupa parsarea optiunilor mai exista argumente in plus, le consideram invalide
    if (optind < argc) {
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}

// functie simpla care scrie un mesaj intr-un pipe anonim
void send_text(int fd, const char *message)
{
    // trimitem mesajul prin pipe folosind write, verificand daca scrierea a avut succes
    if (write(fd, message, strlen(message) + 1U) < 0) {
        perror("write pipe");
        exit(EXIT_FAILURE);
    }
}

// functie simpla care citeste un mesaj dintr-un pipe anonim
void receive_text(int fd)
{
    char buffer[MESSAGE_SIZE]; // buffer pentru mesajul primit
    ssize_t bytes_read; // variabila in care stocam numarul de bytes cititi pentru a verifica daca citirea a avut succes

    bytes_read = read(fd, buffer, sizeof(buffer)); // citim mesajul din pipe folosind read

    // verificam daca citirea a avut succes, altfel afisam eroarea si iesim
    if (bytes_read < 0) {
        perror("read pipe");
        exit(EXIT_FAILURE);
    }
}

// functie folosita pentru a inchide toate pipe-urile dintr-un vector
void close_all_pipes(int (*pipes)[2], int count)
{
    // parcurgem fiecare pipe si inchidem atat capatul de citire, cat si capatul de scriere
    for (int index = 0; index < count; index++) {
        // inchidem capatul de citire al pipe-ului curent
        if (close(pipes[index][PIPE_READ]) != 0) {
            perror("close pipe read");
        }

        // inchidem capatul de scriere al pipe-ului curent
        if (close(pipes[index][PIPE_WRITE]) != 0) {
            perror("close pipe write");
        }
    }
}

// functie executata de fiecare proces din lantul secundar Pj.1, Pj.2, ..., Pj.m
void subchain_child(int parent_process, int child_index, int chain, int (*pipes)[2])
{
    char message[MESSAGE_SIZE]; // buffer pentru mesajul construit de procesul curent din lant
    int result; // variabila in care stocam rezultatul apelului la snprintf

    // fiecare proces copil pastreaza doar capatul de citire din pipe-ul anterior si capatul de scriere in pipe-ul urmator
    // restul capetelor de pipe trebuie inchise pentru a evita descriptorii inutili deschisi
    for (int index = 0; index <= chain; index++) {
        // inchidem capatul de citire daca nu este pipe-ul din care citeste copilul curent
        if (index != child_index - 1) {
            if (close(pipes[index][PIPE_READ]) != 0) {
                perror("close unused read");
                exit(EXIT_FAILURE);
            }
        }

        // inchidem capatul de scriere daca nu este pipe-ul in care scrie copilul curent
        if (index != child_index) {
            if (close(pipes[index][PIPE_WRITE]) != 0) {
                perror("close unused write");
                exit(EXIT_FAILURE);
            }
        }
    }

    receive_text(pipes[child_index - 1][PIPE_READ]); // procesul curent asteapta mesajul de la procesul anterior din lant

    // daca suntem la ultimul copil din lant, mesajul se intoarce catre procesul principal Pj
    if (child_index == chain) {
        result = snprintf(message, sizeof(message),
                          "P%d.%d -> P%d: [PID=%ld PPID=%ld] te salut P%d!\n",
                          parent_process, child_index, parent_process,
                          (long)getpid(), (long)getppid(), parent_process);
    } else {
        // daca nu suntem la ultimul copil, trimitem mesajul mai departe catre urmatorul copil din lant
        result = snprintf(message, sizeof(message),
                          "P%d.%d -> P%d.%d: [PID=%ld PPID=%ld] te salut P%d.%d\n",
                          parent_process, child_index, parent_process, child_index + 1,
                          (long)getpid(), (long)getppid(), parent_process, child_index + 1);
    }

    // verificam daca snprintf a avut succes si daca mesajul generat se incadreaza in bufferul alocat
    if (result < 0 || (size_t)result >= sizeof(message)) {
        perror("snprintf subchain message");
        exit(EXIT_FAILURE);
    }

    // afisam mesajul construit pe stdout pentru a putea fi vizualizat in consola
    if (printf("%s", message) < 0) {
        perror("printf");
        exit(EXIT_FAILURE);
    }

    // folosim fflush pentru a ne asigura ca mesajul este scris efectiv in consola inainte de a fi trimis prin pipe
    if (fflush(stdout) != 0) {
        perror("fflush");
        exit(EXIT_FAILURE);
    }

    send_text(pipes[child_index][PIPE_WRITE], message); // trimitem mesajul catre urmatorul proces din lant sau inapoi catre Pj

    // inchidem capatul de citire folosit de copilul curent
    if (close(pipes[child_index - 1][PIPE_READ]) != 0) {
        perror("close child read");
    }

    // inchidem capatul de scriere folosit de copilul curent
    if (close(pipes[child_index][PIPE_WRITE]) != 0) {
        perror("close child write");
    }

    exit(EXIT_SUCCESS);
}

// functie care creeaza lantul secundar de m procese pentru un proces principal Pj
void run_subchain(int parent_process, int chain)
{
    int (*pipes)[2]; // vector de pipe-uri folosit pentru comunicarea in lantul secundar
    pid_t *pids; // vector de pid-uri pentru procesele copil din lantul secundar
    char message[MESSAGE_SIZE]; // buffer pentru mesajul trimis de procesul principal catre primul copil din lant
    int result; // variabila in care stocam rezultatul apelului la snprintf

    // alocam pipe-urile pentru lantul secundar
    // avem chain + 1 pipe-uri (m secundare + Pj) 
    pipes = calloc((size_t)(chain + 1), sizeof(*pipes));
    if (pipes == NULL) {
        perror("calloc subchain pipes");
        exit(EXIT_FAILURE);
    }

    // alocam vectorul de pid-uri pentru procesele copil din lant
    pids = calloc((size_t)chain, sizeof(*pids));
    if (pids == NULL) {
        perror("calloc subchain pids");
        free(pipes);
        exit(EXIT_FAILURE);
    }

    // cream pipe-urile necesare pentru lantul secundar
    // avem nevoie de chain + 1 pipe-uri
    for (int index = 0; index <= chain; index++) {
        // verificam daca pipe-ul a fost creat cu succes, altfel afisam eroarea, eliberam memoria alocata si iesims
        if (pipe(pipes[index]) != 0) {
            perror("pipe subchain");
            free(pids);
            free(pipes);
            exit(EXIT_FAILURE);
        }
    }

    // cream procesele secundare
    for (int child_index = 1; child_index <= chain; child_index++) {
        pid_t pid; // pid-ul procesului copil creat

        pid = fork(); // cream un proces copil folosind fork

        // verificam daca fork a avut succes
        if (pid < 0) {
            perror("fork subchain");
            close_all_pipes(pipes, chain + 1);
            free(pids);
            free(pipes);
            exit(EXIT_FAILURE);
        }

        // daca suntem in procesul copil, executam functia specifica pentru copilul din lant
        if (pid == 0) {
            subchain_child(parent_process, child_index, chain, pipes);
        }

        pids[child_index - 1] = pid; // stocam pid-ul copilului pentru a putea face waitpid mai tarziu
    }

    // procesul principal pastreaza doar capatul de scriere catre primul copil din lant si capatul de citire de la ultimul copil din lant
    // restul capetelor de pipe sunt inchise
    for (int index = 0; index <= chain; index++) {
        // procesul principal pastreaza doar scrierea in primul pipe
        if (index != 0) {
            if (close(pipes[index][PIPE_WRITE]) != 0) {
                perror("close parent write");
            }
        }

        // procesul principal pastreaza doar citirea din ultimul pipe
        if (index != chain) {
            if (close(pipes[index][PIPE_READ]) != 0) {
                perror("close parent read");
            }
        }
    }

    // construim mesajul prin care procesul principal Pj porneste lantul secundar
    result = snprintf(message, sizeof(message),
                      "P%d -> P%d.1: [PID=%ld PPID=%ld] te salut P%d.1\n",
                      parent_process, parent_process, (long)getpid(), (long)getppid(), parent_process);

    // verificam daca snprintf a avut succes si daca mesajul generat se incadreaza in bufferul alocat
    if (result < 0 || (size_t)result >= sizeof(message)) {
        perror("snprintf first subchain message");
        exit(EXIT_FAILURE);
    }

    // afisam mesajul construit pe stdout pentru a putea fi vizualizat in consola
    if (printf("%s", message) < 0) {
        perror("printf");
        exit(EXIT_FAILURE);
    }

    // folosim fflush pentru a ne asigura ca mesajul este scris efectiv in consola inainte de a fi trimis prin pipe
    if (fflush(stdout) != 0) {
        perror("fflush");
        exit(EXIT_FAILURE);
    }

    send_text(pipes[0][PIPE_WRITE], message); // Pj trimite mesajul catre primul copil din lant, adica Pj.1
    receive_text(pipes[chain][PIPE_READ]); // Pj asteapta mesajul inapoi de la ultimul copil din lant, adica Pj.m

    // inchidem capatul de scriere folosit de procesul principal
    if (close(pipes[0][PIPE_WRITE]) != 0) {
        perror("close first subchain write");
    }

    // inchidem capatul de citire folosit de procesul principal
    if (close(pipes[chain][PIPE_READ]) != 0) {
        perror("close last subchain read");
    }

    // asteptam terminarea tuturor proceselor copil din lantul secundar
    for (int index = 0; index < chain; index++) {
        if (waitpid(pids[index], NULL, 0) < 0) {
            perror("waitpid subchain");
        }
    }

    free(pids); // eliberam memoria alocata pentru vectorul de pid-uri din lant
    free(pipes); // eliberam memoria alocata pentru vectorul de pipe-uri din lant
}

// functie care trimite mesajul mai departe in ring-ul principal
void send_ring_message(int fd, int from_process, int to_process)
{
    char message[MESSAGE_SIZE]; // buffer pentru mesajul construit
    int result; // variabila in care stocam rezultatul apelului la snprintf

    // construim mesajul care circula intre procesele principale din ring
    result = snprintf(message, sizeof(message),
                      "P%d -> P%d: [PID=%ld PPID=%ld] te salut P%d\n",
                      from_process, to_process, (long)getpid(), (long)getppid(), to_process);

    // verificam daca snprintf a avut succes si daca mesajul generat se incadreaza in bufferul alocat
    if (result < 0 || (size_t)result >= sizeof(message)) {
        perror("snprintf ring message");
        exit(EXIT_FAILURE);
    }

    // afisam mesajul construit pe stdout pentru a putea fi vizualizat in consola
    if (printf("%s", message) < 0) {
        perror("printf");
        exit(EXIT_FAILURE);
    }

    // folosim fflush pentru a ne asigura ca mesajul este scris efectiv in consola inainte de a fi trimis prin pipe
    if (fflush(stdout) != 0) {
        perror("fflush");
        exit(EXIT_FAILURE);
    }

    send_text(fd, message); // trimitem mesajul prin pipe catre urmatorul proces principal din ring
}

// functie executata de procesele copil din ring-ul principal
void ring_child(int process_index, int processes, int chain, int (*ring_pipes)[2])
{
    int input_pipe = process_index - FIRST_CHILD_PROCESS; // indexul pipe-ului de unde citeste procesul curent
    int output_pipe = process_index - 1; // indexul pipe-ului unde scrie procesul curent
    int next_process = process_index + 1; // numarul urmatorului proces principal din ring

    // daca procesul curent este ultimul din ring, urmatorul proces devine P1
    if (process_index == processes) {
        next_process = 1;
    }

    // fiecare copil pastreaza doar capatul de citire din pipe-ul anterior si capatul de scriere catre pipe-ul urmator
    // restul capetelor de pipe sunt inchise pentru a evita descriptorii inutili
    for (int index = 0; index < processes; index++) {
        // inchidem capetele de citire care nu sunt folosite de procesul curent
        if (index != input_pipe) {
            if (close(ring_pipes[index][PIPE_READ]) != 0) {
                perror("close unused ring read");
                exit(EXIT_FAILURE);
            }
        }

        // inchidem capetele de scriere care nu sunt folosite de procesul curent
        if (index != output_pipe) {
            if (close(ring_pipes[index][PIPE_WRITE]) != 0) {
                perror("close unused ring write");
                exit(EXIT_FAILURE);
            }
        }
    }

    receive_text(ring_pipes[input_pipe][PIPE_READ]); // procesul curent asteapta mesajul de la procesul anterior din ring

    // dupa ce procesul principal primeste mesajul, isi ruleaza lantul secundar
    run_subchain(process_index, chain);

    // apoi trimite mesajul mai departe in ring-ul principal
    send_ring_message(ring_pipes[output_pipe][PIPE_WRITE], process_index, next_process);

    // inchidem capatul de citire folosit de procesul curent
    if (close(ring_pipes[input_pipe][PIPE_READ]) != 0) {
        perror("close ring input");
    }

    // inchidem capatul de scriere folosit de procesul curent
    if (close(ring_pipes[output_pipe][PIPE_WRITE]) != 0) {
        perror("close ring output");
    }

    exit(EXIT_SUCCESS);
}

int main(int argc, char *argv[])
{
    int processes = 0; // numarul de procese principale din ring, setat prin argumentele din linia de comanda
    int chain = 0; // numarul de procese din lantul secundar pentru fiecare proces principal
    int (*ring_pipes)[2]; // vector de pipe-uri pentru comunicarea intre procesele principale din ring
    pid_t *pids; // vector de pid-uri pentru procesele copil din ring-ul principal
    int child_count = 0; // numarul de procese copil create in ring-ul principal

    // parseaza argumentele din linia de comanda pentru a obtine numarul de procese si lungimea lantului
    if (parse_arguments(argc, argv, &processes, &chain) != EXIT_SUCCESS) {
        usage(argv[0]);
        return EXIT_FAILURE;
    }

    // caz special: daca exista doar P1, acesta isi ruleaza lantul secundar
    // si apoi afisam intoarcerea mesajului catre el insusi
    if (processes == 1) {
        run_subchain(1, chain); // P1 isi ruleaza lantul secundar

        // afisam mesajul prin care P1 trimite inapoi catre el insusi
        if (printf("P1 -> P1: [PID=%ld PPID=%ld] te salut P1\n",
                   (long)getpid(), (long)getppid()) < 0) {
            perror("printf");
            return EXIT_FAILURE;
        }

        // golim bufferul stdout pentru a ne asigura ca mesajul apare in consola
        if (fflush(stdout) != 0) {
            perror("fflush");
            return EXIT_FAILURE;
        }

        return EXIT_SUCCESS;
    }

    // alocam vectorul de pipe-uri pentru ring-ul principal
    ring_pipes = calloc((size_t)processes, sizeof(*ring_pipes));
    if (ring_pipes == NULL) {
        perror("calloc ring_pipes");
        return EXIT_FAILURE;
    }

    // alocam vectorul de pid-uri pentru procesele copil
    pids = calloc((size_t)(processes - 1), sizeof(*pids));
    if (pids == NULL) {
        perror("calloc pids");
        free(ring_pipes);
        return EXIT_FAILURE;
    }

    // cream cate un pipe pentru fiecare legatura din ring
    for (int index = 0; index < processes; index++) {
        if (pipe(ring_pipes[index]) != 0) {
            perror("pipe ring");
            free(pids);
            free(ring_pipes);
            return EXIT_FAILURE;
        }
    }

    // cream procesele copil
    // P1 ramane procesul parinte
    for (int process_index = FIRST_CHILD_PROCESS; process_index <= processes; process_index++) {
        pid_t pid; // pid-ul procesului copil creat

        pid = fork(); // cream un proces copil folosind fork

        // verificam daca fork a avut succes
        if (pid < 0) {
            perror("fork ring");
            close_all_pipes(ring_pipes, processes);
            free(pids);
            free(ring_pipes);
            return EXIT_FAILURE;
        }

        // daca suntem in procesul copil, apelam functia care se ocupa de rolul copilului in ring
        if (pid == 0) {
            ring_child(process_index, processes, chain, ring_pipes);
        }

        pids[child_count] = pid; // stocam pid-ul copilului creat pentru a putea astepta terminarea lui
        child_count++; // incrementam numarul de procese copil create
    }

    // parintele P1 pastreaza doar capatul de scriere catre P2 si capatul de citire de la Pn
    // restul capetelor de pipe sunt inchise
    for (int index = 0; index < processes; index++) {
        // P1 pastreaza doar citirea din ultimul pipe, adica mesajul Pn -> P1
        if (index != processes - 1) {
            if (close(ring_pipes[index][PIPE_READ]) != 0) {
                perror("close parent unused ring read");
            }
        }

        // P1 pastreaza doar scrierea in primul pipe, adica mesajul P1 -> P2
        if (index != 0) {
            if (close(ring_pipes[index][PIPE_WRITE]) != 0) {
                perror("close parent unused ring write");
            }
        }
    }

    // P1 isi ruleaza lantul secundar, apoi porneste comunicarea in ring
    run_subchain(1, chain); // P1 ruleaza lantul secundar
    send_ring_message(ring_pipes[0][PIPE_WRITE], 1, FIRST_CHILD_PROCESS); // P1 trimite mesaj catre P2 pentru a porni ring-ul principal

    // P1 asteapta mesajul de intoarcere de la ultimul proces
    receive_text(ring_pipes[processes - 1][PIPE_READ]);

    // inchidem capatul de scriere folosit de P1 pentru mesajul P1 -> P2
    if (close(ring_pipes[0][PIPE_WRITE]) != 0) {
        perror("close parent ring write");
    }

    // inchidem capatul de citire folosit de P1 pentru mesajul Pn -> P1
    if (close(ring_pipes[processes - 1][PIPE_READ]) != 0) {
        perror("close parent ring read");
    }

    // P1 asteapta terminarea tuturor proceselor copil din ring-ul principal
    for (int index = 0; index < child_count; index++) {
        if (waitpid(pids[index], NULL, 0) < 0) {
            perror("waitpid ring");
        }
    }

    free(pids); // eliberam memoria alocata pentru vectorul de pid-uri
    free(ring_pipes); // eliberam memoria alocata pentru vectorul de pipe-uri

    return EXIT_SUCCESS;
}
/*
gcc -std=c17 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror -pthread -D_POSIX_C_SOURCE=200809L app3.c -o app3

clang-tidy app3.c -- -std=c17
8 warnings generated.
Suppressed 8 warnings (8 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well.

./app3 -p 3 -c 2
P1 -> P1.1: [PID=4421 PPID=4404] te salut P1.1
P1.1 -> P1.2: [PID=4424 PPID=4421] te salut P1.2
P1.2 -> P1: [PID=4425 PPID=4421] te salut P1!
P1 -> P2: [PID=4421 PPID=4404] te salut P2
P2 -> P2.1: [PID=4422 PPID=4421] te salut P2.1
P2.1 -> P2.2: [PID=4426 PPID=4422] te salut P2.2
P2.2 -> P2: [PID=4427 PPID=4422] te salut P2!
P2 -> P3: [PID=4422 PPID=4421] te salut P3
P3 -> P3.1: [PID=4423 PPID=4421] te salut P3.1
P3.1 -> P3.2: [PID=4428 PPID=4423] te salut P3.2
P3.2 -> P3: [PID=4429 PPID=4423] te salut P3!
P3 -> P1: [PID=4423 PPID=4421] te salut P1

valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./app3 -p 2 -c 2
==4469== Memcheck, a memory error detector
==4469== Copyright (C) 2002-2022, and GNU GPL'd, by Julian Seward et al.
==4469== Using Valgrind-3.22.0 and LibVEX; rerun with -h for copyright info
==4469== Command: ./app3 -p 2 -c 2
==4469==
P1 -> P1.1: [PID=4469 PPID=4440] te salut P1.1
P1.1 -> P1.2: [PID=4471 PPID=4469] te salut P1.2
P1.2 -> P1: [PID=4472 PPID=4469] te salut P1!
==4471==
==4471== HEAP SUMMARY:
==4471==     in use at exit: 52 bytes in 4 blocks
==4471==   total heap usage: 5 allocs, 1 frees, 1,076 bytes allocated
==4471==
==4471== 4 bytes in 1 blocks are still reachable in loss record 1 of 4
==4471==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==4471==    by 0x10A40C: main (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4471==
==4471== 8 bytes in 1 blocks are still reachable in loss record 2 of 4
==4471==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==4471==    by 0x109B76: run_subchain (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4471==    by 0x10A5DB: main (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4471==
==4471== 16 bytes in 1 blocks are still reachable in loss record 3 of 4
==4471==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==4471==    by 0x10A3D3: main (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4471==
==4471== 24 bytes in 1 blocks are still reachable in loss record 4 of 4
==4471==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==4471==    by 0x109B37: run_subchain (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4471==    by 0x10A5DB: main (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4471==
==4471== LEAK SUMMARY:
==4471==    definitely lost: 0 bytes in 0 blocks
==4471==    indirectly lost: 0 bytes in 0 blocks
==4471==      possibly lost: 0 bytes in 0 blocks
==4471==    still reachable: 52 bytes in 4 blocks
==4471==         suppressed: 0 bytes in 0 blocks
==4471==
==4471== For lists of detected and suppressed errors, rerun with: -s
==4471== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
==4472==
==4472== HEAP SUMMARY:
==4472==     in use at exit: 52 bytes in 4 blocks
==4472==   total heap usage: 5 allocs, 1 frees, 1,076 bytes allocated
==4472==
==4472== 4 bytes in 1 blocks are still reachable in loss record 1 of 4
==4472==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==4472==    by 0x10A40C: main (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4472==
==4472== 8 bytes in 1 blocks are still reachable in loss record 2 of 4
==4472==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==4472==    by 0x109B76: run_subchain (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4472==    by 0x10A5DB: main (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4472==
==4472== 16 bytes in 1 blocks are still reachable in loss record 3 of 4
==4472==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==4472==    by 0x10A3D3: main (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4472==
==4472== 24 bytes in 1 blocks are still reachable in loss record 4 of 4
==4472==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==4472==    by 0x109B37: run_subchain (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4472==    by 0x10A5DB: main (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4472==
==4472== LEAK SUMMARY:
==4472==    definitely lost: 0 bytes in 0 blocks
==4472==    indirectly lost: 0 bytes in 0 blocks
==4472==      possibly lost: 0 bytes in 0 blocks
==4472==    still reachable: 52 bytes in 4 blocks
==4472==         suppressed: 0 bytes in 0 blocks
==4472==
==4472== For lists of detected and suppressed errors, rerun with: -s
==4472== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
P1 -> P2: [PID=4469 PPID=4440] te salut P2
P2 -> P2.1: [PID=4470 PPID=4469] te salut P2.1
P2.1 -> P2.2: [PID=4473 PPID=4470] te salut P2.2
P2.2 -> P2: [PID=4474 PPID=4470] te salut P2!
==4473==
==4473== HEAP SUMMARY:
==4473==     in use at exit: 52 bytes in 4 blocks
==4473==   total heap usage: 5 allocs, 1 frees, 1,076 bytes allocated
==4473==
==4473== 4 bytes in 1 blocks are still reachable in loss record 1 of 4
==4473==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==4473==    by 0x10A40C: main (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4473==
==4473== 8 bytes in 1 blocks are still reachable in loss record 2 of 4
==4473==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==4473==    by 0x109B76: run_subchain (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4473==    by 0x10A22E: ring_child (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4473==    by 0x10A518: main (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4473==
==4473== 16 bytes in 1 blocks are still reachable in loss record 3 of 4
==4473==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==4473==    by 0x10A3D3: main (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4473==
==4473== 24 bytes in 1 blocks are still reachable in loss record 4 of 4
==4473==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==4473==    by 0x109B37: run_subchain (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4473==    by 0x10A22E: ring_child (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4473==    by 0x10A518: main (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4473==
==4473== LEAK SUMMARY:
==4473==    definitely lost: 0 bytes in 0 blocks
==4473==    indirectly lost: 0 bytes in 0 blocks
==4473==      possibly lost: 0 bytes in 0 blocks
==4473==    still reachable: 52 bytes in 4 blocks
==4473==         suppressed: 0 bytes in 0 blocks
==4473==
==4473== For lists of detected and suppressed errors, rerun with: -s
==4473== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
==4474==
==4474== HEAP SUMMARY:
==4474==     in use at exit: 52 bytes in 4 blocks
==4474==   total heap usage: 5 allocs, 1 frees, 1,076 bytes allocated
==4474==
==4474== 4 bytes in 1 blocks are still reachable in loss record 1 of 4
==4474==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==4474==    by 0x10A40C: main (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4474==
==4474== 8 bytes in 1 blocks are still reachable in loss record 2 of 4
==4474==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==4474==    by 0x109B76: run_subchain (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4474==    by 0x10A22E: ring_child (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4474==    by 0x10A518: main (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4474==
==4474== 16 bytes in 1 blocks are still reachable in loss record 3 of 4
==4474==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==4474==    by 0x10A3D3: main (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4474==
==4474== 24 bytes in 1 blocks are still reachable in loss record 4 of 4
==4474==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==4474==    by 0x109B37: run_subchain (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4474==    by 0x10A22E: ring_child (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4474==    by 0x10A518: main (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4474==
==4474== LEAK SUMMARY:
==4474==    definitely lost: 0 bytes in 0 blocks
==4474==    indirectly lost: 0 bytes in 0 blocks
==4474==      possibly lost: 0 bytes in 0 blocks
==4474==    still reachable: 52 bytes in 4 blocks
==4474==         suppressed: 0 bytes in 0 blocks
==4474==
==4474== For lists of detected and suppressed errors, rerun with: -s
==4474== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
P2 -> P1: [PID=4470 PPID=4469] te salut P1
==4470==
==4470== HEAP SUMMARY:
==4470==     in use at exit: 20 bytes in 2 blocks
==4470==   total heap usage: 5 allocs, 3 frees, 1,076 bytes allocated
==4470==
==4470== 4 bytes in 1 blocks are still reachable in loss record 1 of 2
==4470==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==4470==    by 0x10A40C: main (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4470==
==4470== 16 bytes in 1 blocks are still reachable in loss record 2 of 2
==4470==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==4470==    by 0x10A3D3: main (in /mnt/c/users/trombalau/pcd/tema7/app3)
==4470==
==4470== LEAK SUMMARY:
==4470==    definitely lost: 0 bytes in 0 blocks
==4470==    indirectly lost: 0 bytes in 0 blocks
==4470==      possibly lost: 0 bytes in 0 blocks
==4470==    still reachable: 20 bytes in 2 blocks
==4470==         suppressed: 0 bytes in 0 blocks
==4470==
==4470== For lists of detected and suppressed errors, rerun with: -s
==4470== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
==4469==
==4469== HEAP SUMMARY:
==4469==     in use at exit: 0 bytes in 0 blocks
==4469==   total heap usage: 5 allocs, 5 frees, 1,076 bytes allocated
==4469==
==4469== All heap blocks were freed -- no leaks are possible
==4469==
==4469== For lists of detected and suppressed errors, rerun with: -s
==4469== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)

valgrind --tool=helgrind ./app3 -p 2 -c 2
==4487== Helgrind, a thread error detector
==4487== Copyright (C) 2007-2017, and GNU GPL'd, by OpenWorks LLP et al.
==4487== Using Valgrind-3.22.0 and LibVEX; rerun with -h for copyright info
==4487== Command: ./app3 -p 2 -c 2
==4487==
P1 -> P1.1: [PID=4487 PPID=4440] te salut P1.1
P1.1 -> P1.2: [PID=4489 PPID=4487] te salut P1.2
==4489==
==4489== Use --history-level=approx or =none to gain increased speed, at
==4489== the cost of reduced accuracy of conflicting-access information
==4489== For lists of detected and suppressed errors, rerun with: -s
==4489== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
P1.2 -> P1: [PID=4490 PPID=4487] te salut P1!
==4490==
==4490== Use --history-level=approx or =none to gain increased speed, at
==4490== the cost of reduced accuracy of conflicting-access information
==4490== For lists of detected and suppressed errors, rerun with: -s
==4490== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
P1 -> P2: [PID=4487 PPID=4440] te salut P2
P2 -> P2.1: [PID=4488 PPID=4487] te salut P2.1
P2.1 -> P2.2: [PID=4491 PPID=4488] te salut P2.2
P2.2 -> P2: [PID=4492 PPID=4488] te salut P2!
==4491==
==4491== Use --history-level=approx or =none to gain increased speed, at
==4491== the cost of reduced accuracy of conflicting-access information
==4491== For lists of detected and suppressed errors, rerun with: -s
==4491== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
==4492==
==4492== Use --history-level=approx or =none to gain increased speed, at
==4492== the cost of reduced accuracy of conflicting-access information
==4492== For lists of detected and suppressed errors, rerun with: -s
==4492== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
P2 -> P1: [PID=4488 PPID=4487] te salut P1
==4488==
==4488== Use --history-level=approx or =none to gain increased speed, at
==4488== the cost of reduced accuracy of conflicting-access information
==4488== For lists of detected and suppressed errors, rerun with: -s
==4488== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
==4487==
==4487== Use --history-level=approx or =none to gain increased speed, at
==4487== the cost of reduced accuracy of conflicting-access information
==4487== For lists of detected and suppressed errors, rerun with: -s
==4487== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
*/