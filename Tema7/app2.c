/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 7: app2.c
 * token-ring cu pipe-uri cu nume (FIFO).
 *
 * Programul primeste numarul de procese cu -p sau --processes.
 * P1 trimite mesaj catre P2, P2 catre P3, ..., iar ultimul proces trimite inapoi catre P1.
 */
#define _POSIX_C_SOURCE 200809L // activeaza functii POSIX folosite in tema, cum ar fi fork, mkfifo si waitpid

#include <errno.h> // errno, ENOENT, EEXIST
#include <fcntl.h> // open, O_RDWR
#include <getopt.h> // getopt_long, struct option
#include <limits.h> // INT_MAX
#include <stdio.h> // printf, fprintf, perror, snprintf
#include <stdlib.h> // calloc, free, strtol, EXIT_SUCCESS, EXIT_FAILURE
#include <string.h> // strlen
#include <sys/stat.h> // mkfifo
#include <sys/wait.h> // waitpid
#include <unistd.h> // fork, read, write, close, unlink, getpid, getppid


#define FIRST_CHILD_PROCESS 2 // primul proces copil este P2, P1 ramane procesul parinte
#define FIFO_NAME_SIZE 128 // lungimea maxima pentru numele unui fifo
#define MESSAGE_SIZE 256 // dimensiunea mesajelor trimise prin pipe/fifo
#define FIFO_PERMISSIONS 0600 // permisiuni pentru fifo-urile create in /tmp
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
static void usage(const char *program)
{
    if (fprintf(stderr, "Utilizare: %s -p N\n", program) < 0) {
        perror("fprintf");
    }
    if (fprintf(stderr, "          %s --processes N\n", program) < 0) {
        perror("fprintf");
    }
}

// functie care parseaza argumentele primite din linia de comanda
// folosim getopt_long pentru a accepta atat -p, cat si --processes
static int parse_arguments(int argc, char *argv[], int *processes)
{
    int option; // variabila in care getopt_long stocheaza optiunea curenta
    int option_index = 0; // index folosit de getopt_long pentru a marca pozitia in vectorul de optiuni lungi

    // lista de optiuni lungi acceptate de program
    // --processes este echivalent cu -p
    static struct option long_options[] = {
        {"processes", required_argument, NULL, 'p'},
        {NULL, 0, NULL, 0}
    };
    // verificam daca pointerul pentru numarul de procese este valid
    if (processes == NULL) {
        return EXIT_FAILURE;
    }

    *processes = 0; // initializam numarul de procese cu 0 pentru a detecta daca a fost setat de getopt_long

    // resetam optind pentru cazul in care functia ar fi apelata de mai multe ori
    optind = 1;

    // parsam optiunile din linia de comanda folosind getopt_long
    // p: inseamna ca optiunea -p are nevoie de argument
    while ((option = getopt_long(argc, argv, "p:", long_options, &option_index)) != -1) {
        // verificam ce optiune a fost parsata si o procesam corespunzator
        switch (option) {
        // daca optiunea este -p sau --processes, incercam sa convertim argumentul intr-un int pozitiv
        case 'p':
            if (parse_positive_int(optarg, processes) != EXIT_SUCCESS) {
                usage(argv[0]);
                return EXIT_FAILURE;
            }
            break;
        // daca optiunea nu este recunoscuta, afisam modul de utilizare
        default:
            usage(argv[0]);
            return EXIT_FAILURE;
        }
    }

    // daca nu s-a primit -p sau --processes, valoarea ramane 0
    if (*processes <= 0) {
        usage(argv[0]);
        return EXIT_FAILURE;
    }

    // daca dupa parsarea optiunilor mai exista argumente in plus, le consideram invalide
    if (optind < argc) {
        usage(argv[0]);
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}

// functie care construieste numele unui fifo in functie de procesele intre care se comunica
void make_fifo_name(char *name, size_t size, long base_pid, int from_process, int to_process)
{
    // construim numele fifo-ului folosind snprintf pentru a evita depasirile de buffer
    int result = snprintf(name, size, "/tmp/pcd_tema7_%ld_p%d_p%d.fifo", base_pid, from_process, to_process);
    // verificam daca snprintf a avut succes si daca numele generat se incadreaza in bufferul alocat
    if (result < 0 || (size_t)result >= size) {
        perror("snprintf fifo name");
        exit(EXIT_FAILURE);
    }
}

// functie care sterge fifo-urile create, ca sa nu ramana fisiere temporare in /tmp
void delete_fifos(char (*fifo_names)[FIFO_NAME_SIZE], int processes)
{
    // iteram prin toate fifo-urile create si incercam sa le stergem folosind unlink
    // daca unlink esueaza din cauza ca fisierul nu exista, ignoram eroarea, altfel o afisam
    for (int index = 0; index < processes; index++) {
        // daca a esuat stergerea fifo-ului si eroarea nu este ENOENT (fisierul nu exista), afisam eroarea
        if (unlink(fifo_names[index]) != 0 && errno != ENOENT) {
            perror("unlink fifo");
        }
    }
}

// functie care construieste si trimite mesajul prin fifo
void send_message(int fd, int from_process, int to_process)
{
    char message[MESSAGE_SIZE]; // buffer pentru mesajul construit
    int result; // variabila in care stocam rezultatul apelului la snprintf pentru a verifica daca mesajul a fost construit corect

    result = snprintf(message, sizeof(message),
                      "P%d -> P%d: [PID=%ld PPID=%ld] te salut P%d <nume fifo: P%d -> P%d>\n",
                      from_process, to_process, (long)getpid(), (long)getppid(),
                      to_process, from_process, to_process);
    // verificam daca snprintf a avut succes si daca mesajul generat se incadreaza in bufferul alocat
    if (result < 0 || (size_t)result >= sizeof(message)) {
        perror("snprintf message");
        exit(EXIT_FAILURE);
    }
    // afisam mesajul construit pe stdout pentru a putea fi vizualizat in consola
    if (printf("%s", message) < 0) {
        perror("printf");
        exit(EXIT_FAILURE);
    }
    // folosim fflush pentru a ne asigura ca mesajul este scris efectiv in consola inainte de a fi trimis prin fifo
    if (fflush(stdout) != 0) {
        perror("fflush");
        exit(EXIT_FAILURE);
    }
    // trimitem mesajul prin fifo folosind write, verificand daca scrierea a avut succes
    if (write(fd, message, strlen(message) + 1U) < 0) {
        perror("write fifo");
        exit(EXIT_FAILURE);
    }
}

// functie care citeste mesajul primit prin fifo
void receive_message(int fd)
{
    char buffer[MESSAGE_SIZE]; // buffer pentru mesajul primit
    ssize_t bytes_read; // variabila in care stocam numarul de bytes cititi pentru a verifica daca citirea a avut succes

    bytes_read = read(fd, buffer, sizeof(buffer)); // citim mesajul din fifo folosind read
    // verificam daca citirea a avut succes, altfel afisam eroarea si
    if (bytes_read < 0) {
        perror("read fifo");
        exit(EXIT_FAILURE);
    }
}

// functie executata de fiecare proces copil din ring-ul cu fifo
void child_work(int process_index, int processes, char (*fifo_names)[FIFO_NAME_SIZE])
{
    int previous_fifo = process_index - FIRST_CHILD_PROCESS; // indexul fifo-ului de unde citeste procesul curent
    int next_fifo = process_index - 1; // indexul fifo-ului unde scrie procesul curent
    int next_process = process_index + 1; // numarul urmatorului proces in ring, folosit pentru constructia mesajului
    int input_fd; // descriptorul de fisier pentru fifo-ul de unde citeste procesul curent
    int output_fd; // descriptorul de fisier pentru fifo-ul unde scrie procesul curent
    // daca procesul curent este ultimul din ring, urmatorul proces devine P1
    if (process_index == processes) {
        next_process = 1;
    }
    // deschidem fifo-urile pentru citire si scriere. Deschiderea se face in modul O_RDWR pentru a evita blocarea daca nu exista un scriitor/cititor la celalalt capat
    input_fd = open(fifo_names[previous_fifo], O_RDWR);
    // verificam daca deschiderea a avut succes, altfel afisam eroarea si iesim
    if (input_fd < 0) {
        perror("open input fifo");
        exit(EXIT_FAILURE);
    }
    // deschidem fifo-ul pentru scriere, verificand daca operatia a avut succes. Daca deschiderea esueaza, inchidem fifo-ul de citire si iesim
    output_fd = open(fifo_names[next_fifo], O_RDWR);
    if (output_fd < 0) {
        perror("open output fifo");

        if (close(input_fd) != 0) {
            perror("close input_fd");
        }

        exit(EXIT_FAILURE);
    }

    receive_message(input_fd); // procesul curent asteapta sa primeasca mesajul de la procesul anterior in ring
    send_message(output_fd, process_index, next_process); // dupa ce a primit mesajul, procesul curent construieste si trimite mesajul catre urmatorul proces din ring
    // dupa ce a trimis mesajul, procesul curent inchide ambele fifo-uri si iese
    if (close(input_fd) != 0) {
        perror("close input_fd");
    }

    if (close(output_fd) != 0) {
        perror("close output_fd");
    }

    exit(EXIT_SUCCESS);
}

int main(int argc, char *argv[])
{
    int processes = 0; // numarul de procese din ring, care va fi setat prin argumentele din linia de comanda
    char (*fifo_names)[FIFO_NAME_SIZE]; // vector de stringuri pentru a stoca numele fifo-urilor create, alocat dinamic dupa ce se cunoaste numarul de procese
    pid_t *pids; // vector de pid-uri pentru a stoca pid-urile proceselor copil create, alocat dinamic dupa ce se cunoaste numarul de procese
    long base_pid; // pid-ul procesului parinte, folosit pentru a construi nume unice pentru fifo-uri
    int child_count = 0; // numarul de procese copil create, folosit pentru a itera corect in vectorul de pid-uri
    // parseaza argumentele din linia de comanda pentru a obtine numarul de procese, verificand daca acesta este valid
    if (parse_arguments(argc, argv, &processes) != EXIT_SUCCESS) {
        return EXIT_FAILURE;
    }
    // alocam dinamic vectorii pentru numele fifo-urilor si pid-urile proceselor copil, verificand daca alocarea a avut succes
    // folosim calloc pentru a ne asigura ca memoria alocata este initializata cu 0
    fifo_names = calloc((size_t)processes, sizeof(*fifo_names)); 
    if (fifo_names == NULL) {
        perror("calloc fifo_names");
        return EXIT_FAILURE;
    }

    pids = calloc((size_t)processes, sizeof(*pids));
    if (pids == NULL) {
        perror("calloc pids");
        free(fifo_names);
        return EXIT_FAILURE;
    }

    base_pid = (long)getpid(); // obtinem pid-ul procesului parinte
    // cream fifo-urile necesare pentru comunicarea in ring, verificand daca fiecare fifo a fost creat cu succes
    // daca crearea unui fifo esueaza, stergem toate fifo-urile create pana atunci, eliberam memoria alocata si iesim
    for (int index = 0; index < processes; index++) {
        int from_process = index + 1; // numarul procesului de unde vine mesajul pentru fifo-ul curent
        int to_process = from_process + 1; // numarul procesului unde merge mesajul pentru fifo-ul curent
        // daca procesul de unde vine mesajul este ultimul din ring, urmatorul proces devine P1
        if (from_process == processes) {
            to_process = 1;
        }
        // construim numele fifo-ului curent folosind pid-ul procesului parinte si numerele proceselor intre care se comunica
        make_fifo_name(fifo_names[index], FIFO_NAME_SIZE, base_pid, from_process, to_process);
        // cream fifo-ul curent folosind mkfifo, verificand daca operatia a avut succes 
        // daca fifo-ul exista deja, continuam fara eroare
        if (mkfifo(fifo_names[index], FIFO_PERMISSIONS) != 0 && errno != EEXIST) {
            perror("mkfifo");
            delete_fifos(fifo_names, processes); // stergem fifo-urile create pana acum pentru a nu lasa fisiere temporare in /tmp
            free(pids);
            free(fifo_names);
            return EXIT_FAILURE;
        }
    }
    // cream procesele copil pentru ring, fiecare proces copil va executa functia child_work care se ocupa de primirea mesajului, trimiterea mesajului si inchiderea fifo-urilor
    for (int process_index = FIRST_CHILD_PROCESS; process_index <= processes; process_index++) {
        pid_t pid = fork(); // cream un proces copil folosind fork, verificand daca operatia a avut succes

        if (pid < 0) {
            perror("fork");
            delete_fifos(fifo_names, processes);
            free(pids);
            free(fifo_names);
            return EXIT_FAILURE;
        }
        // daca suntem in copil, apelam functia child_work pentru a indeplini rolul procesului copil in ring
        if (pid == 0) {
            child_work(process_index, processes, fifo_names);
        }

        pids[child_count] = pid; // stocam pid-ul procesului copil creat in vectorul de pid-uri pentru a putea astepta ulterior terminarea acestora
        child_count++; // incrementam numarul de procese copil create
    }
    // daca exista doar P1, acesta trebuie sa trimita mesajul catre el insusi pentru a respecta cerinta ca fiecare proces sa primeasca si sa trimita un mesaj
    if (processes == 1) {
        // deschidem fifo-ul pentru P1 
        int fifo_fd = open(fifo_names[0], O_RDWR); 
        // verificam daca deschiderea a avut succes, altfel stergem fifo-ul, eliberam memoria alocata si iesim
        if (fifo_fd < 0) {
            perror("open fifo P1");
            delete_fifos(fifo_names, processes);
            free(pids);
            free(fifo_names);
            return EXIT_FAILURE;
        }

        send_message(fifo_fd, 1, 1); // P1 trimite mesaj catre el insusi
        receive_message(fifo_fd); // P1 asteapta sa primeasca mesajul inapoi pentru a respecta cerinta ca fiecare proces sa primeasca un mesaj
        // dupa ce a trimis si primit mesajul, P1 inchide fifo-ul si iese
        if (close(fifo_fd) != 0) {
            perror("close fifo_fd");
        }
    } else {
        // daca exista mai multi procese, P1 trebuie sa trimita mesajul catre P2 si sa astepte mesajul inapoi de la ultimul proces din ring
        // deschidem fifo-ul pentru P1 -> P2 si fifo-ul pentru ultimul proces -> P1, verificand daca operatiile au avut succes
        int first_output_fd = open(fifo_names[0], O_RDWR);
        int last_input_fd;

        if (first_output_fd < 0) {
            perror("open first fifo");
            delete_fifos(fifo_names, processes);
            free(pids);
            free(fifo_names);
            return EXIT_FAILURE;
        }

        last_input_fd = open(fifo_names[processes - 1], O_RDWR);
        if (last_input_fd < 0) {
            perror("open last fifo");

            if (close(first_output_fd) != 0) {
                perror("close first_output_fd");
            }

            delete_fifos(fifo_names, processes);
            free(pids);
            free(fifo_names);
            return EXIT_FAILURE;
        }

        send_message(first_output_fd, 1, FIRST_CHILD_PROCESS); // P1 trimite mesaj catre P2 pentru a porni comunicarea in ring
        receive_message(last_input_fd); // P1 asteapta sa primeasca mesajul inapoi de la ultimul proces din ring pentru a respecta cerinta ca fiecare proces sa primeasca un mesaj
        
        // dupa ce a trimis si primit mesajul, P1 inchide ambele fifo
        if (close(first_output_fd) != 0) {
            perror("close first_output_fd");
        }

        if (close(last_input_fd) != 0) {
            perror("close last_input_fd");
        }
    }
    // P1 asteapta terminarea tuturor proceselor copil folosind waitpid, verificand daca fiecare apel a avut succes
    for (int index = 0; index < child_count; index++) {
        if (waitpid(pids[index], NULL, 0) < 0) {
            perror("waitpid");
        }
    }

    delete_fifos(fifo_names, processes); // stergem fifo-urile create pentru a nu lasa fisiere temporare in /tmp
    free(pids); // eliberam memoria alocata pentru vectorul de pid-uri
    free(fifo_names); // eliberam memoria alocata pentru vectorul de nume de fifo-uri

    return EXIT_SUCCESS;
}
/*
gcc -std=c17 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror -pthread -D_POSIX_C_SOURCE=200809L app2.c -o app2

clang-tidy app2.c -- -std=c17
8 warnings generated.
Suppressed 8 warnings (8 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well.

./app2 -p 5
P1 -> P2: [PID=4416 PPID=4404] te salut P2 <nume fifo: P1 -> P2>
P2 -> P3: [PID=4417 PPID=4416] te salut P3 <nume fifo: P2 -> P3>
P3 -> P4: [PID=4418 PPID=4416] te salut P4 <nume fifo: P3 -> P4>
P4 -> P5: [PID=4419 PPID=4416] te salut P5 <nume fifo: P4 -> P5>
P5 -> P1: [PID=4420 PPID=4416] te salut P1 <nume fifo: P5 -> P1>

valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./app2 -p 3
==4466== Memcheck, a memory error detector
==4466== Copyright (C) 2002-2022, and GNU GPL'd, by Julian Seward et al.
==4466== Using Valgrind-3.22.0 and LibVEX; rerun with -h for copyright info
==4466== Command: ./app2 -p 3
==4466==
P1 -> P2: [PID=4466 PPID=4440] te salut P2 <nume fifo: P1 -> P2>
P2 -> P3: [PID=4467 PPID=4466] te salut P3 <nume fifo: P2 -> P3>
P3 -> P1: [PID=4468 PPID=4466] te salut P1 <nume fifo: P3 -> P1>
==4467==
==4467== HEAP SUMMARY:
==4467==     in use at exit: 396 bytes in 2 blocks
==4467==   total heap usage: 3 allocs, 1 frees, 1,420 bytes allocated
==4467==
==4467== 12 bytes in 1 blocks are still reachable in loss record 1 of 2
==4467==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==4467==    by 0x109B53: main (in /mnt/c/users/trombalau/pcd/tema7/app2)
==4467==
==4467== 384 bytes in 1 blocks are still reachable in loss record 2 of 2
==4467==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==4467==    by 0x109B1D: main (in /mnt/c/users/trombalau/pcd/tema7/app2)
==4467==
==4467== LEAK SUMMARY:
==4467==    definitely lost: 0 bytes in 0 blocks
==4467==    indirectly lost: 0 bytes in 0 blocks
==4467==      possibly lost: 0 bytes in 0 blocks
==4467==    still reachable: 396 bytes in 2 blocks
==4467==         suppressed: 0 bytes in 0 blocks
==4467==
==4467== For lists of detected and suppressed errors, rerun with: -s
==4467== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
==4468==
==4468== HEAP SUMMARY:
==4468==     in use at exit: 396 bytes in 2 blocks
==4468==   total heap usage: 3 allocs, 1 frees, 1,420 bytes allocated
==4468==
==4468== 12 bytes in 1 blocks are still reachable in loss record 1 of 2
==4468==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==4468==    by 0x109B53: main (in /mnt/c/users/trombalau/pcd/tema7/app2)
==4468==
==4468== 384 bytes in 1 blocks are still reachable in loss record 2 of 2
==4468==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==4468==    by 0x109B1D: main (in /mnt/c/users/trombalau/pcd/tema7/app2)
==4468==
==4468== LEAK SUMMARY:
==4468==    definitely lost: 0 bytes in 0 blocks
==4468==    indirectly lost: 0 bytes in 0 blocks
==4468==      possibly lost: 0 bytes in 0 blocks
==4468==    still reachable: 396 bytes in 2 blocks
==4468==         suppressed: 0 bytes in 0 blocks
==4468==
==4468== For lists of detected and suppressed errors, rerun with: -s
==4468== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
==4466==
==4466== HEAP SUMMARY:
==4466==     in use at exit: 0 bytes in 0 blocks
==4466==   total heap usage: 3 allocs, 3 frees, 1,420 bytes allocated
==4466==
==4466== All heap blocks were freed -- no leaks are possible
==4466==
==4466== For lists of detected and suppressed errors, rerun with: -s
==4466== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)

valgrind --tool=helgrind ./app2 -p 3
==4484== Helgrind, a thread error detector
==4484== Copyright (C) 2007-2017, and GNU GPL'd, by OpenWorks LLP et al.
==4484== Using Valgrind-3.22.0 and LibVEX; rerun with -h for copyright info
==4484== Command: ./app2 -p 3
==4484==
P1 -> P2: [PID=4484 PPID=4440] te salut P2 <nume fifo: P1 -> P2>
P2 -> P3: [PID=4485 PPID=4484] te salut P3 <nume fifo: P2 -> P3>
P3 -> P1: [PID=4486 PPID=4484] te salut P1 <nume fifo: P3 -> P1>
==4485==
==4485== Use --history-level=approx or =none to gain increased speed, at
==4485== the cost of reduced accuracy of conflicting-access information
==4485== For lists of detected and suppressed errors, rerun with: -s
==4485== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
==4486==
==4486== Use --history-level=approx or =none to gain increased speed, at
==4486== the cost of reduced accuracy of conflicting-access information
==4486== For lists of detected and suppressed errors, rerun with: -s
==4486== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
==4484==
==4484== Use --history-level=approx or =none to gain increased speed, at
==4484== the cost of reduced accuracy of conflicting-access information
==4484== For lists of detected and suppressed errors, rerun with: -s
==4484== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
*/