/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 6: helpers.h
 * Functiile din acest fisier sunt folosite atat de server1.c cat si de server2.c pentru a executa comenzile primite de la client si a construi raspunsurile corespunzatoare.
 * Am pus logica aici ca sa nu scriu acelasi cod de doua ori.
 */

#ifndef HELPERS_H
#define HELPERS_H

#include <stdio.h> // snprintf, perror, fprintf
#include <stdlib.h> // exit, EXIT_FAILURE
#include <string.h> // strcmp, strncmp, strlen, memset
#include <unistd.h> // pipe, fork, dup2, read, close, execl
#include <sys/types.h> // pid_t
#include <sys/wait.h> // waitpid
#include <time.h> // time, time_t
#include <errno.h> // errno

#define BUFFER_SIZE 8192 // dimensiunea bufferului pentru cereri si raspunsuri
#define STATS_BUFFER_SIZE (BUFFER_SIZE / 2) // dimensiunea bufferului pentru stocarea output-ului comenzilor de stats 
#define SERVER_PORT 8080 // portul folosit de serverul din partea 1
#define UNIX_SOCKET_PATH "/tmp/pcd_socket" // path-ul socketului UNIX folosit de serverul din partea a 2-a

#define SECONDS_PER_MINUTE 60 // numarul de secunde intr-un minut
#define SECONDS_PER_HOUR 3600 // numarul de secunde intr-o ora
#define SECONDS_PER_DAY 86400 // numarul de secunde intr-o zi
#define UPTIME_BUFFER_SIZE 128 // dimensiunea bufferului pentru stocarea stringului de uptime formatat


// functie care executa o comanda in shell si captureaza output-ul (atât stdout cât și stderr) in bufferul dat
// bazata pe structura din tema 3, apoi adaaptata si pentru partea de bonus tasks de la nivelul A
int my_system(const char *command, char *output_buffer, size_t buffer_size)
{
    // validam parametrii de intrare
    if (command == NULL || output_buffer == NULL || buffer_size == 0) {
        return -1;
    }

    memset(output_buffer, 0, buffer_size); // initializam bufferul de output cu 0 

    // cream pipe-ul prin care citim output-ul comenzii
    int pipe_fds[2]; // pipe_fds[0] pentru citire, pipe_fds[1] pentru scriere
    // daca pipe esueaza, afisam mesaj de eroare si returnam -1
    if (pipe(pipe_fds) < 0) {
        perror("pipe");
        return -1;
    }

    // facem fork ca sa executam comanda in copil
    pid_t child_pid = fork();
    // daca fork esueaza, afisam mesaj de eroare, inchidem pipe-ul si returnam -1
    if (child_pid < 0) {
        perror("fork");
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        return -1;
    }
    // verificam daca suntem in copil 
    if (child_pid == 0) {
        // copilul scrie in pipe, deci nu are nevoie de capatul de citire
        close(pipe_fds[0]);

        // redirectionam stdout in pipe
        if (dup2(pipe_fds[1], STDOUT_FILENO) < 0) {
            perror("dup2 stdout");
            exit(EXIT_FAILURE);
        }

        // redirectionam si stderr ca sa prindem si eventualele erori
        if (dup2(pipe_fds[1], STDERR_FILENO) < 0) {
            perror("dup2 stderr");
            exit(EXIT_FAILURE);
        }

        close(pipe_fds[1]); // inchidem capatul de scriere original, nu mai avem nevoie de el dupa redirectionare

        // executam comanda prin shell precum am facut in tema 3
        execl("/bin/sh", "sh", "-c", command, (char *)NULL);

        perror("execl"); // daca execl esueaza, afisam mesaj de eroare si iesim cu cod de eroare
        exit(EXIT_FAILURE);
    }

    // parintele doar citeste din pipe
    close(pipe_fds[1]);

    size_t total_bytes_read = 0; // retinem cati bytes am citit pana acum in bufferul de output
    ssize_t bytes_read; // retinem cati bytes am citit in ultima operatie de read
    // cat timp nu am umplut bufferul de output, continuam sa citim din pipe
    while (total_bytes_read < buffer_size - 1) {
        // citim din pipe in bufferul de output, incepand de la pozitia unde am ramas ultima data
        bytes_read = read(pipe_fds[0], output_buffer + total_bytes_read, buffer_size - 1 - total_bytes_read);
        // daca a fost o eroare la citire, afisam mesaj de eroare si iesim din bucla
        if (bytes_read < 0) {
            perror("read pipe");
            break;
        }
        // daca bytes_read este 0, inseamna ca am ajuns la finalul output-ului comenzii, deci iesim din bucla
        if (bytes_read == 0) {
            break;
        }
        total_bytes_read += (size_t)bytes_read; // actualizam cati bytes am citit pana acum
    }

    output_buffer[total_bytes_read] = '\0'; // adaugam terminator de string la finalul output-ului citit
    close(pipe_fds[0]); // inchidem capatul de citire al pipe-ului dupa ce am terminat de citit

    int child_exit_status; // retinem statusul de exit al copilului pentru a putea verifica daca comanda a fost executata cu succes
    // asteptam ca procesul copil sa se termine si retinem statusul de exit
    if (waitpid(child_pid, &child_exit_status, 0) < 0) {
        perror("waitpid");
        return -1;
    }

    return 0;
}
// functie help pentru a formata timpul de uptime al serverului intr-un format usor de citit
void format_uptime(time_t server_start_time, char *buffer, size_t size)
{
    time_t now = time(NULL); // timpul curent
    time_t full_seconds = now - server_start_time; // calculam cate secunde au trecut de la startul serverului

    long days = full_seconds / SECONDS_PER_DAY; // calculam cate zile au trecut
    full_seconds %= SECONDS_PER_DAY; // actualizam cate secunde au ramas dupa ce am scazut zilele
    long hours = full_seconds / SECONDS_PER_HOUR; // calculam cate ore au trecut din secunda ramasa
    full_seconds %= SECONDS_PER_HOUR; // actualizam cate secunde au ramas dupa ce am scazut orele
    long minutes = full_seconds / SECONDS_PER_MINUTE; // calculam cate minute au trecut din secunda ramasa
    long seconds = full_seconds % SECONDS_PER_MINUTE; // cate secunde au ramas dupa ce am scazut minutele
    // formatarea stringului de uptime in format mai usor de citit
    if(snprintf(buffer, size, "%ldd %02ldh:%02ldmin:%02ldsec", days, hours, minutes, seconds) < 0) {
        perror("snprintf");
    }
}
// functie care se ocupa de procesarea cererilor primite de la client si construirea raspunsurilor corespunzatoare
void handle_stats(char *response_buffer, size_t response_size)
{
    char top_output[STATS_BUFFER_SIZE]; // buffer pentru output-ul comenzii top, care contine informatii despre CPU si procese
    char free_output[STATS_BUFFER_SIZE / 2]; // buffer pentru output-ul comenzii free, care contine informatii despre memorie in MB
    char vmstat_output[STATS_BUFFER_SIZE / 2]; // buffer pentru output-ul comenzii vmstat, care contine informatii despre memorie virtuala si I-O

    // luam cateva informatii despre sistem
    // luam primele 15 linii din output-ul comenzii top pentru a avea o idee despre utilizarea CPU-ului si procesele care ruleaza
    my_system("top -bn1 | head -15", top_output, sizeof(top_output)); 
    my_system("free -m", free_output, sizeof(free_output)); // luam informatii despre memorie in MB folosind comanda free -m
    my_system("vmstat 1 1", vmstat_output, sizeof(vmstat_output)); // luam informatii despre memorie virtuala si I-O folosind comanda vmstat
    // construim raspunsul care va fi trimis la client, concatenand informatiile obtinute
    if(snprintf(response_buffer, response_size, "=== Statistici CPU si procese ===\n%s\n" "=== Memorie (MB) ===\n%s\n" "=== Memorie virtuala / I-O ===\n%s\n", top_output, free_output, vmstat_output) < 0) {
        perror("snprintf");
    }
}

// functie care se ocupa de procesarea cererilor primite de la client si construirea raspunsurilor corespunzatoare
void process_request(const char *request, char *response_buffer, size_t response_size, time_t server_start_time)
{
    // daca cererea este uptime
    if (strcmp(request, "uptime") == 0) {
        char uptime_string[UPTIME_BUFFER_SIZE]; // buffer pentru uptime-ul formatat al serverului
        format_uptime(server_start_time, uptime_string, sizeof(uptime_string)); // formateaza uptime-ul serverului
        // construim raspunsul care va fi trimis la client
        if(snprintf(response_buffer, response_size,"Server is UP for %s", uptime_string) < 0) {
            perror("snprintf");
        }
        // afisam in consola serverului ce raspuns trimitem la client pentru a putea urmari ce se intampla
        if(fprintf(stdout, " ::: Trimit uptime catre client...\n") < 0) {
            perror("fprintf");
        }
    } else if (strcmp(request, "stats") == 0) {
        // daca cererea este stats, construim raspunsul care va fi trimis la client cu informatii despre CPU, memorie si I-O
        handle_stats(response_buffer, response_size); 
        // afisam in consola serverului ce raspuns trimitem la client pentru a putea urmari ce se intampla
        if(fprintf(stdout, " ::: Trimit stats catre client...\n") < 0) {
            perror("fprintf");
        }
    } else if (strncmp(request, "cmd:", 4) == 0) {
        // daca cererea incepe cu cmd:, inseamna ca clientul vrea sa execute o comanda in shell, deci extragem comanda din cerere
        // comanda incepe de la pozitia 4 in cerere, adica dupa "cmd:"
        const char *shell_command = request + 4; 
        // daca comanda este goala, adica clientul a trimis doar "cmd:" fara nicio comanda dupa, atunci construim un raspuns de eroare
        // altfel, daca comanda nu este goala, o executam cu my_system si capturam output-ul pentru a-l trimite la client
        if (strlen(shell_command) == 0) {
            if(snprintf(response_buffer, response_size, "Eroare: nu ai dat nicio comanda dupa cmd:") < 0) {
                perror("snprintf");
            }
        } else {
            my_system(shell_command, response_buffer, response_size);
        }
        // afisam in consola serverului ce raspuns trimitem la client pentru a putea urmari ce se intampla
        if(fprintf(stdout, " ::: Trimit output-ul comenzii catre client...\n") < 0) {
            perror("fprintf");
        }
    } else if (strcmp(request, "quit") == 0) {
        // daca cererea este quit, construim raspunsul care va fi trimis la client pentru a confirma ca am primit cererea de quit si ca inchidem conexiunea
        if(snprintf(response_buffer, response_size, "Bye!") < 0) {
            perror("snprintf");
        }
        // afisam in consola serverului ce raspuns trimitem la client pentru a putea urmari ce se intampla
        if(fprintf(stdout, " ::: Clientul a cerut inchiderea conexiunii.\n") < 0) {
            perror("fprintf");
        }
    } else {
        // daca cererea nu este recunoscuta, construim un raspuns de eroare care sa includa si comanda necunoscuta trimisa de client, precum si comenzile disponibile
        if(snprintf(response_buffer, response_size, "Comanda necunoscuta: '%s'\n" "Comenzi disponibile: uptime | stats | cmd:<comanda> | quit", request) < 0) {
            perror("snprintf");
        }
    }
}


#endif
/*
gcc helpers.h -o helpers

clang-tidy helpers.h -- -std=c17
1 warning generated.
Suppressed 1 warnings (1 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well.
*/