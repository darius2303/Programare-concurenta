/**
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 10: p1_unix_sender
 * Programul se conecteaza la serverul pe socket UNIX si trimite un mesaj.
 */

#include <stdio.h>       // perror() pentru afisarea erorilor.
#include <stdlib.h>      // EXIT_SUCCESS si EXIT_FAILURE.
#include <string.h>      // strlen(), memset() si strncpy().
#include <sys/socket.h>  // socket() si connect().
#include <sys/un.h>      // struct sockaddr_un pentru socket-uri UNIX locale.
#include <unistd.h>      // write() si close().

#define DEFAULT_UNIX_PATH "/tmp/tema10_unix_socket"  // Fisierul implicit pentru socket-ul local.

// main se conecteaza la serverul pe socket UNIX si trimite un mesaj.
int main(int argc, char **argv)
{
    // message este textul trimis prin socket-ul UNIX; argv[1] il poate schimba.
    const char *message = argc >= 2 ? argv[1] : "salut din socket UNIX\n";
    // path este calea catre socket-ul UNIX; argv[2] o poate schimba.
    const char *path = argc >= 3 ? argv[2] : DEFAULT_UNIX_PATH;

    // fd este descriptorul socket-ului UNIX.
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd == -1) {
        perror("socket");
        return EXIT_FAILURE;
    }

    // addr pastreaza calea socket-ului local unde asculta serverul.
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, path, sizeof(addr.sun_path) - 1);

    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("connect");
        close(fd);
        return EXIT_FAILURE;
    }

    write(fd, message, strlen(message));
    close(fd);
    return EXIT_SUCCESS;
}
