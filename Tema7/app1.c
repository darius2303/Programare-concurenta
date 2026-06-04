/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 7: app1.c
 * Simulam redirectarile de forma:
 *   CMD < fisier
 *   CMD > fisier
 *
 * Folosim doua procese copil si un pipe anonim.
 */
#define _POSIX_C_SOURCE 200809L // activeaza functii POSIX folosite in tema, cum ar fi pipe, fork, mkfifo si waitpid

#include <fcntl.h> // open, O_RDONLY, O_WRONLY, O_CREAT, O_TRUNC
#include <stdio.h> // printf, fprintf, perror
#include <stdlib.h> // exit, EXIT_SUCCESS, EXIT_FAILURE
#include <string.h> // strcmp
#include <sys/wait.h> // waitpid
#include <unistd.h> // pipe, fork, read, write, close, dup2, execl


#define ARG_COUNT 4 // numarul de argumente asteptate pentru app1
#define ARG_CMD 1 // pozitia comenzii in argv
#define ARG_OPERATOR 2 // pozitia operatorului < sau > in argv
#define ARG_FILE 3 // pozitia numelui fisierului in argv
#define PIPE_READ 0 // capatul de citire al pipe-ului
#define PIPE_WRITE 1 // capatul de scriere al pipe-ului
#define BUFFER_SIZE 4096 // dimensiunea bufferului folosit la citire/scriere
#define FILE_PERMISSIONS 0644 // permisiuni pentru fisierul creat la redirectarea cu >

// functie care afiseaza modul corect de rulare al programului
static void usage(const char *program)
{
    if (fprintf(stderr, "Utilizare:\n") < 0) {
        perror("fprintf");
    }
    if (fprintf(stderr, "  %s \"CMD\" '<' fisier\n", program) < 0) {
        perror("fprintf");
    }
    if (fprintf(stderr, "  %s \"CMD\" '>' fisier\n", program) < 0) {
        perror("fprintf");
    }
}

// functie executata de primul copil pentru operatorul <
// citeste fisierul si scrie continutul in pipe
void copy_file_to_pipe(const char *file_name, int pipe_write_fd)
{
    // deschidem fisierul de intrare pentru citire
    int input_fd = open(file_name, O_RDONLY);
    // daca fisierul nu exista sau nu poate fi deschis, afisam eroarea si iesim
    if (input_fd < 0) {
        perror("open input file");
        exit(EXIT_FAILURE);
    }

    char buffer[BUFFER_SIZE]; // buffer pentru transferul datelor
    ssize_t bytes_read = read(input_fd, buffer, sizeof(buffer)); // citim din fisier in buffer
    // cat timp mai sunt date in fisier, le scriem in pipe
    while (bytes_read > 0) {
        ssize_t bytes_written = write(pipe_write_fd, buffer, (size_t)bytes_read); // scriem in pipe
        // verificam daca scrierea a avut succes, altfel afisam eroarea si iesim
        if (bytes_written < 0) {
            perror("write pipe");
            if (close(input_fd) != 0) {
                perror("close input_fd");
            }
            exit(EXIT_FAILURE);
        }
        bytes_read = read(input_fd, buffer, sizeof(buffer)); // citim urmatoarele date din fisier
    }
    // daca citirea a esuat, afisam eroarea
    if (bytes_read < 0) {
        perror("read input file");
        exit(EXIT_FAILURE);
    }
    // inchidem fisierul si capatul de scriere al pipe-ului
    if (close(input_fd) != 0) {
        perror("close input_fd");
    }
    if (close(pipe_write_fd) != 0) {
        perror("close pipe_write_fd");
    }

    exit (EXIT_SUCCESS);
}

// functie executata de al doilea copil pentru operatorul <
// redirecteaza pipe-ul pe stdin si executa comanda
void execute_command_with_stdin(const char *command, int pipe_read_fd)
{
    // redirectionam stdin sa citeasca din capatul de citire al pipe-ului
    if (dup2(pipe_read_fd, STDIN_FILENO) < 0) {
        perror("dup2 stdin");
        exit(EXIT_FAILURE);
    }
    // inchidem capatul de citire al pipe-ului, deoarece nu mai avem nevoie de el
    if (close(pipe_read_fd) != 0) {
        perror("close pipe_read_fd");
        exit(EXIT_FAILURE);
    }
    // executam comanda folosind /bin/sh -c pentru a permite folosirea de redirectionari, pipe-uri sau alte constructii shell in comanda
    execl("/bin/sh", "sh", "-c", command, (char *)NULL);
    perror("execl"); // daca execl esueaza, afisam eroarea si iesim
    exit(EXIT_FAILURE);
}

// functie care implementeaza cazul CMD < FILE folosind doua procese copil
int input_redirection(const char *command, const char *file_name)
{
    int pipe_fd[2]; // pipe_fd[0] va fi capatul de citire, pipe_fd[1] va fi capatul de scriere
    // cream pipe-ul anonim pentru comunicarea intre cele doua procese copil
    if (pipe(pipe_fd) != 0) {
        perror("pipe");
        return EXIT_FAILURE;
    }
    // primul copil va citi din fisier si va scrie in pipe
    pid_t file_pid = fork();
    // daca fork esueaza, afisam eroarea si iesim
    if (file_pid < 0) {
        perror("fork file child");
        return EXIT_FAILURE;
    }
    // verificam daca suntem in copil
    if (file_pid == 0) {
        // inchidem capatul de citire al pipe-ului, deoarece acest copil doar scrie in pipe
        if (close(pipe_fd[PIPE_READ]) != 0) {
            perror("close pipe read");
            exit(EXIT_FAILURE);
        }
        // apelam functia care citeste din fisier si scrie in pipe
        copy_file_to_pipe(file_name, pipe_fd[PIPE_WRITE]);
    }
    // al doilea copil va citi din pipe si va executa comanda
    pid_t command_pid = fork();
    // daca fork esueaza, afisam eroarea si iesim
    if (command_pid < 0) {
        perror("fork command child");
        return EXIT_FAILURE;
    }
    // verificam daca suntem in copil
    if (command_pid == 0) {
        // inchidem capatul de scriere al pipe-ului, deoarece acest copil doar citeste din pipe
        if (close(pipe_fd[PIPE_WRITE]) != 0) {
            perror("close pipe write");
            exit(EXIT_FAILURE);
        }
        // apelam functia care redirectioneaza pipe-ul pe stdin si executa comanda
        execute_command_with_stdin(command, pipe_fd[PIPE_READ]);
    }

    // in procesul parinte, inchidem ambele capete ale pipe-ului, deoarece nu avem nevoie de ele
    if (close(pipe_fd[PIPE_READ]) != 0) {
        perror("close parent read");
    }
    if (close(pipe_fd[PIPE_WRITE]) != 0) {
        perror("close parent write");
    }
    // asteptam ca ambii copii sa isi termine executia
    if (waitpid(file_pid, NULL, 0) < 0) {
        perror("waitpid file child");
        return EXIT_FAILURE;
    }
    if (waitpid(command_pid, NULL, 0) < 0) {
        perror("waitpid command child");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}

// functie care executa o comanda si trimite stdout-ul in pipe
void execute_command_to_pipe(const char *command, int pipe_write_fd)
{
    // redirectionam stdout sa scrie in capatul de scriere al pipe-ului
    if (dup2(pipe_write_fd, STDOUT_FILENO) < 0) {
        perror("dup2 stdout");
        exit(EXIT_FAILURE);
    }
    // inchidem capatul de scriere al pipe-ului, deoarece nu mai avem nevoie de el dupa redirectionare
    if (close(pipe_write_fd) != 0) {
        perror("close pipe_write_fd");
        exit(EXIT_FAILURE);
    }
    // executam comanda folosind /bin/sh -c pentru a permite folosirea de redirectionari, pipe-uri sau alte constructii shell in comanda
    execl("/bin/sh", "sh", "-c", command, (char *)NULL);
    perror("execl"); // daca execl esueaza, afisam eroarea si iesim
    exit(EXIT_FAILURE);
}

// functie care citeste din pipe si scrie rezultatul in fisier
void copy_pipe_to_file(const char *file_name, int pipe_read_fd)
{
    // deschidem fisierul de iesire pentru scriere (creat daca nu exista, trunchiat daca exista)
    int output_fd = open(file_name, O_WRONLY | O_CREAT | O_TRUNC, FILE_PERMISSIONS);
    // daca fisierul nu poate fi creat sau deschis pentru scriere, afisam eroarea si iesim
    if (output_fd < 0) {
        perror("open output file");
        exit(EXIT_FAILURE);
    }

    char buffer[BUFFER_SIZE]; // buffer pentru transferul datelor
    ssize_t bytes_read = read(pipe_read_fd, buffer, sizeof(buffer)); // citim din pipe in buffer
    // cat timp mai sunt date in pipe, le scriem in fisier
    while (bytes_read > 0) {
        ssize_t bytes_written = write(output_fd, buffer, (size_t)bytes_read); // scriem in fisier
        // verificam daca scrierea a avut succes, altfel afisam eroarea si iesim
        if (bytes_written < 0) {
            perror("write output file");
            if (close(output_fd) != 0) {
                perror("close output_fd");
            }
            exit(EXIT_FAILURE);
        }
        bytes_read = read(pipe_read_fd, buffer, sizeof(buffer)); // citim urmatoarele date din pipe
    }
    // daca citirea a esuat, afisam eroarea
    if (bytes_read < 0) {
        perror("read pipe");
        exit(EXIT_FAILURE);
    }
    // inchidem fisierul si capatul de citire al pipe-ului
    if (close(output_fd) != 0) {
        perror("close output_fd");
    }
    if (close(pipe_read_fd) != 0) {
        perror("close pipe_read_fd");
    }

    exit(EXIT_SUCCESS);
}

// functie care implementeaza cazul CMD > FILE folosind doua procese copil
int output_redirection(const char *command, const char *file_name)
{
    int pipe_fd[2]; // pipe_fd[0] va fi capatul de citire, pipe_fd[1] va fi capatul de scriere
    // cream pipe-ul anonim pentru comunicarea intre cele doua procese copil
    if (pipe(pipe_fd) != 0) {
        perror("pipe");
        return EXIT_FAILURE;
    }
    // primul copil va executa comanda si va scrie rezultatul in pipe
    pid_t command_pid = fork();
    // daca fork esueaza, afisam eroarea si iesim
    if (command_pid < 0) {
        perror("fork command child");
        return EXIT_FAILURE;
    }
    // verificam daca suntem in copil
    if (command_pid == 0) {
        // inchidem capatul de citire al pipe-ului, deoarece acest copil doar scrie in pipe
        if (close(pipe_fd[PIPE_READ]) != 0) {
            perror("close pipe read");
            exit(EXIT_FAILURE);
        }
        // apelam functia care executa comanda si trimite stdout-ul in pipe
        execute_command_to_pipe(command, pipe_fd[PIPE_WRITE]);
    }
    // al doilea copil va citi din pipe si va scrie rezultatul in fisier
    pid_t file_pid = fork();
    // daca fork esueaza, afisam eroarea si iesim
    if (file_pid < 0) {
        perror("fork file child");
        return EXIT_FAILURE;
    }
    // verificam daca suntem in copil
    if (file_pid == 0) {
        // inchidem capatul de scriere al pipe-ului, deoarece acest copil doar citeste din pipe
        if (close(pipe_fd[PIPE_WRITE]) != 0) {
            perror("close pipe write");
            exit(EXIT_FAILURE);
        }
        // apelam functia care citeste din pipe si scrie in fisier
        copy_pipe_to_file(file_name, pipe_fd[PIPE_READ]);
    }
    // in procesul parinte, inchidem ambele capete ale pipe-ului, deoarece nu avem nevoie de ele
    if (close(pipe_fd[PIPE_READ]) != 0) {
        perror("close parent read");
    }
    if (close(pipe_fd[PIPE_WRITE]) != 0) {
        perror("close parent write");
    }
    // asteptam ca ambii copii sa isi termine executia
    if (waitpid(command_pid, NULL, 0) < 0) {
        perror("waitpid command child");
        return EXIT_FAILURE;
    }
    if (waitpid(file_pid, NULL, 0) < 0) {
        perror("waitpid file child");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}

int main(int argc, char *argv[])
{
    // verificam daca numarul de argumente este corect, altfel afisam modul de utilizare
    if (argc != ARG_COUNT) {
        usage(argv[0]);
        return EXIT_FAILURE;
    }
    // verificam daca operatorul este < sau > si apelam functia corespunzatoare
    if (strcmp(argv[ARG_OPERATOR], "<") == 0) {
        return input_redirection(argv[ARG_CMD], argv[ARG_FILE]);
    }

    if (strcmp(argv[ARG_OPERATOR], ">") == 0) {
        return output_redirection(argv[ARG_CMD], argv[ARG_FILE]);
    }
    // daca operatorul nu este valid, afisam modul de utilizare
    usage(argv[0]);
    return EXIT_FAILURE;
}
/*
gcc -Wall -Wextra -Wpedantic -g -std=c11 -D_POSIX_C_SOURCE=200809L -pthread app1.c -o app1

clang-tidy app1.c -- -std=c17
8 warnings generated.
Suppressed 8 warnings (8 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well.

printf "ana\nare\nmere\n" > input.txt
./app1 "cat" '<' input.txt
ana
are
mere
./app1 "echo ana" '>' output.txt
cat output.txt
ana

printf "ana\nare\nmere\n" > input.txt
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./app1 "cat" '<' input.txt
==4458== Memcheck, a memory error detector
==4458== Copyright (C) 2002-2022, and GNU GPL'd, by Julian Seward et al.
==4458== Using Valgrind-3.22.0 and LibVEX; rerun with -h for copyright info
==4458== Command: ./app1 cat \< input.txt
==4458==
ana
are
mere
==4459==
==4459== HEAP SUMMARY:
==4459==     in use at exit: 0 bytes in 0 blocks
==4459==   total heap usage: 0 allocs, 0 frees, 0 bytes allocated
==4459==
==4459== All heap blocks were freed -- no leaks are possible
==4459==
==4459== For lists of detected and suppressed errors, rerun with: -s
==4459== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
==4458==
==4458== HEAP SUMMARY:
==4458==     in use at exit: 0 bytes in 0 blocks
==4458==   total heap usage: 0 allocs, 0 frees, 0 bytes allocated
==4458==
==4458== All heap blocks were freed -- no leaks are possible
==4458==
==4458== For lists of detected and suppressed errors, rerun with: -s
==4458== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./app1 "echo ana" '>' output.txt
==4463== Memcheck, a memory error detector
==4463== Copyright (C) 2002-2022, and GNU GPL'd, by Julian Seward et al.
==4463== Using Valgrind-3.22.0 and LibVEX; rerun with -h for copyright info
==4463== Command: ./app1 echo\ ana \> output.txt
==4463==
==4465==
==4465== HEAP SUMMARY:
==4465==     in use at exit: 0 bytes in 0 blocks
==4465==   total heap usage: 0 allocs, 0 frees, 0 bytes allocated
==4465==
==4465== All heap blocks were freed -- no leaks are possible
==4465==
==4465== For lists of detected and suppressed errors, rerun with: -s
==4465== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
==4463==
==4463== HEAP SUMMARY:
==4463==     in use at exit: 0 bytes in 0 blocks
==4463==   total heap usage: 0 allocs, 0 frees, 0 bytes allocated
==4463==
==4463== All heap blocks were freed -- no leaks are possible
==4463==
==4463== For lists of detected and suppressed errors, rerun with: -s
==4463== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)

valgrind --tool=helgrind ./app1 "cat" '<' input.txt
==4476== Helgrind, a thread error detector
==4476== Copyright (C) 2007-2017, and GNU GPL'd, by OpenWorks LLP et al.
==4476== Using Valgrind-3.22.0 and LibVEX; rerun with -h for copyright info
==4476== Command: ./app1 cat \< input.txt
==4476==
ana
are
mere
==4477==
==4477== Use --history-level=approx or =none to gain increased speed, at
==4477== the cost of reduced accuracy of conflicting-access information
==4477== For lists of detected and suppressed errors, rerun with: -s
==4477== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
==4476==
==4476== Use --history-level=approx or =none to gain increased speed, at
==4476== the cost of reduced accuracy of conflicting-access information
==4476== For lists of detected and suppressed errors, rerun with: -s
==4476== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
valgrind --tool=helgrind ./app1 "echo ana" '>' output.txt
==4481== Helgrind, a thread error detector
==4481== Copyright (C) 2007-2017, and GNU GPL'd, by OpenWorks LLP et al.
==4481== Using Valgrind-3.22.0 and LibVEX; rerun with -h for copyright info
==4481== Command: ./app1 echo\ ana \> output.txt
==4481==
==4483==
==4483== Use --history-level=approx or =none to gain increased speed, at
==4483== the cost of reduced accuracy of conflicting-access information
==4483== For lists of detected and suppressed errors, rerun with: -s
==4483== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
==4481==
==4481== Use --history-level=approx or =none to gain increased speed, at
==4481== the cost of reduced accuracy of conflicting-access information
==4481== For lists of detected and suppressed errors, rerun with: -s
==4481== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
*/