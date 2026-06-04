/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 3: execv.c
 * Programul foloseste execv pentru a rula comanda ls -l care afiseaza fisierele din directorul curent in format lung
 */
#include <stdio.h> // perror, printf
#include <stdlib.h> // EXIT_FAILURE, EXIT_SUCCESS
#include <unistd.h> // fork, execv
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
        // cream lista de argumente pentru execv
        char *args[] = {"ls", "-l", NULL};
        // apelam execv cu lista de argumente creata si calea catre executabil
        // apelam execv pentru a rula comanda ls -l care afiseaza fisierele din directorul curent in format lung
        execv("/bin/ls", args);
        // daca execv esueaza, afisam eroarea si iesim cu cod de eroare
        perror("execv");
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
clang-tidy execv.c -- -std=c17
1 warning generated.
Suppressed 1 warnings (1 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well.

./execv
total 120
-rwxrwxrwx 1 darius darius 16224 Mar 22 18:34 execl
-rwxrwxrwx 1 darius darius  1595 Mar 22 18:50 execl.c
-rwxrwxrwx 1 darius darius 16224 Mar 22 18:38 execle
-rwxrwxrwx 1 darius darius  1902 Mar 22 18:49 execle.c
-rwxrwxrwx 1 darius darius 16224 Mar 22 18:42 execlp
-rwxrwxrwx 1 darius darius  1568 Mar 22 18:51 execlp.c
-rwxrwxrwx 1 darius darius 16224 Mar 22 18:51 execv
-rwxrwxrwx 1 darius darius  1608 Mar 22 18:51 execv.c
-rwxrwxrwx 1 darius darius 16224 Mar 22 18:23 execve
-rwxrwxrwx 1 darius darius  1844 Mar 22 18:49 execve.c
-rwxrwxrwx 1 darius darius 16224 Mar 22 17:57 execvp
-rwxrwxrwx 1 darius darius  1742 Mar 22 18:49 execvp.c
Statusul procesului copil: 0
*/