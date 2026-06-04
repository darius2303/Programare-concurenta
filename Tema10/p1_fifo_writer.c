/**
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 10: p1_fifo_writer
 * Programul scrie un mesaj intr-un FIFO care este citit de p1.
 */

#include <fcntl.h>   // open() si O_WRONLY pentru deschiderea FIFO-ului.
#include <stdio.h>   // perror() pentru afisarea erorilor.
#include <stdlib.h>  // EXIT_SUCCESS si EXIT_FAILURE.
#include <string.h>  // strlen() ca sa stim cati bytes trebuie scrisi.
#include <unistd.h>  // write() si close().

#define DEFAULT_FIFO_PATH "/tmp/tema10_fifo"  // FIFO-ul implicit folosit la problema 1.

// main deschide FIFO-ul si scrie un mesaj in el.
int main(int argc, char **argv)
{
    // message este textul scris in FIFO; poate fi schimbat din argv[1].
    const char *message = argc >= 2 ? argv[1] : "salut din FIFO\n";
    // path este calea catre FIFO; argv[2] poate schimba valoarea implicita.
    const char *path = argc >= 3 ? argv[2] : DEFAULT_FIFO_PATH;

    // fd este descriptorul pentru capatul de scriere al FIFO-ului.
    int fd = open(path, O_WRONLY);
    if (fd == -1) {
        perror("open FIFO");
        return EXIT_FAILURE;
    }

    write(fd, message, strlen(message));
    close(fd);
    return EXIT_SUCCESS;
}
