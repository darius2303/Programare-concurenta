/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 3: execvp.c
 * Programul foloseste execvp pentru a rula comanda ls -a care afiseaza toate fisierele din directorul curent, inclusiv cele ascunse
 */
#include <stdio.h> // perror, printf
#include <stdlib.h> // EXIT_FAILURE, EXIT_SUCCESS
#include <unistd.h> // fork, execvp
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
        // cream lista de argumente pentru execvp
        // vom rula comanda ls -a pentru a afisa toate fisierele din directorul curent
        char *args[] = {"ls", "-a", NULL};
        // folosim functia execvp cu lista de argumente creata si numele comenzii pe care o va cauta in PATH
        // spre deosebire de execv, execvp nu necesita calea completa catre executabil, ci doar numele comenzii
        execvp("ls", args);
        // daca execvp esueaza, afisam eroarea si iesim cu cod de eroare
        perror("execvp");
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
clang-tidy execvp.c -- -std=c17
1 warning generated.
Suppressed 1 warnings (1 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well.

./execvp
.   .clang-tidy  execl.c  execle.c  execlp.c  execv.c  execve.c  execvp.c
..  execl        execle   execlp    execv     execve   execvp
Statusul procesului copil: 0
*/