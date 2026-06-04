/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 3: execve.c
 * Programul foloseste execve pentru a rula comanda printenv care afiseaza toate variabilele de mediu ale procesului curent
 */
#include <stdio.h> // perror, printf
#include <stdlib.h> // EXIT_FAILURE, EXIT_SUCCESS
#include <unistd.h> // fork, execve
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
        // cream lista de argumente pentru execve
        // vom rula comanda printenv pentru a afisa variabilele de mediu
        char *args[] = {"printenv", NULL};
        // cream lista de variabile de mediu pentru execve
        // adaugam o variabila de mediu personalizata si PATH pentru a putea rula printenv
        char *envp[] = {"VAR=Hello", "PATH=/bin:/usr/bin", NULL};
        // apelam execve cu lista de argumente creata, calea catre executabil si lista de variabile de mediu
        execve("/usr/bin/printenv", args, envp);
        // daca execve esueaza, afisam eroarea si iesim cu cod de eroare
        perror("execve");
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
clang-tidy execve.c -- -std=c17
1 warning generated.
Suppressed 1 warnings (1 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well.

./execve
VAR=Hello
PATH=/bin:/usr/bin
Statusul procesului copil: 0
*/