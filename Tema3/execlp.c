/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 3: execlp.c
 * Programul foloseste execlp pentru a rula comanda ps care afiseaza toate procesele curente
 */
#include <stdio.h> // perror, printf
#include <stdlib.h> // EXIT_FAILURE, EXIT_SUCCESS
#include <unistd.h> // fork, execlp
#include <sys/wait.h> // waitpid, WEXITSTATUS
#include <sys/types.h> // pid_t

int main() {
    pid_t pid = fork(); // variabila pentru stocarea PID ului procesului copil
    // verificam daca fork a esuat
    // daca fork a esuat, afisam eroarea si returnam cod de eroare
    if (pid < 0) {
        perror("fork");
        return EXIT_FAILURE;
    }
    // verificam daca suntem in procesul copil
    if (pid == 0) {
        // vom folosi execlp pentru a rula comanda ps care afiseaza procesele curente
        // execlp cauta executabilul in directoarele specificate in PATH
        // deci nu este nevoie sa specificam calea completa catre executabil, ci doar numele comenzii
        execlp("ps", "ps", NULL);
        // daca execlp esueaza, afisam eroarea si iesim cu cod de eroare
        perror("execlp");
        exit(EXIT_FAILURE);
    }

    // in procesul parinte, asteptam ca procesul copil sa se termine
    // daca waitpid esueaza, afisam eroarea si returnam cod de eroare
    int status = 0;
    if (waitpid(pid, &status, 0) < 0) {
        perror("waitpid");
        return EXIT_FAILURE;
    }

    // afisam statusul de terminare al procesului copil
    printf("Statusul procesului copil: %d\n", WEXITSTATUS(status));
    return EXIT_SUCCESS;
}
/*
clang-tidy execlp.c -- -std=c17
1 warning generated.
Suppressed 1 warnings (1 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well.

./execlp
    PID TTY          TIME CMD
   3622 pts/0    00:00:00 bash
  16436 pts/0    00:00:00 execlp
  16437 pts/0    00:00:00 ps
Statusul procesului copil: 0
*/