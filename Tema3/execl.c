/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 3: execl.c
 * Programul foloseste execl pentru a rula comanda echo cu argumentele "Hello", "world" pentru a afisa "Hello world" in terminal
 */
#include <stdio.h> // perror, printf
#include <stdlib.h> // EXIT_FAILURE, EXIT_SUCCESS
#include <unistd.h> // fork, execl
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
        // execl primeste o lista de argumente direct in apleul functiei sub forma de stringuri separate, terminata cu NULL
        // vom rula comanda echo cu argumentele "Hello", "world" pentru a afisa "Hello world" in terminal
        execl("/bin/echo", "echo", "Hello", "world", NULL);
        // daca execl esueaza, afisam eroarea si iesim cu cod de eroare
        perror("execl");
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
clang-tidy execl.c -- -std=c17
1 warning generated.
Suppressed 1 warnings (1 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well.

./execl
Hello world
Statusul procesului copil: 0
*/