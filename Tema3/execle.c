/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 3: execle.c
 * Programul foloseste execle pentru a rula comanda printenv cu argumentul "VAR" pentru a afisa valoarea variabilei de mediu VAR 
 */
#include <stdio.h> // perror, printf
#include <stdlib.h> // EXIT_FAILURE, EXIT_SUCCESS
#include <unistd.h> // fork, execle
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
        // cream lista de variabile de mediu pentru execle
        char *envp[] = {"VAR=Hello", "PATH=/bin:/usr/bin", NULL};
        // apleam execle pentru a rula comanda printenv cu argumentul "VAR" pentru a afisa valoarea variabilei de mediu VAR
        // spre deosebire de execve, execle primeste argumentele direct in apelul functiei sub forma de stringuri separate, iar NULL marcheaza sfarsitul listei
        //variabilele de mediu sunt transmise ca ultim argument sub forma unui array de stringuri terminat cu NULL
        execle("/usr/bin/printenv", "printenv", "VAR", NULL, envp);
        // daca execle esueaza, afisam eroarea si iesim cu cod de eroare
        perror("execle");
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
clang-tidy execle.c -- -std=c17
1 warning generated.
Suppressed 1 warnings (1 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well.

./execle
Hello
Statusul procesului copil: 0
*/