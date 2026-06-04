/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 2: app3
 * Programul va citi informatii despre procesele active in sistem din directorul /proc
 * va afisa aceste informatii intr-un format tabelar similar cu cel din exemplul de pe script
 * se bazeaza pe citirea fisierelor /proc/[pid]/status pentru a obtine informatiile necesare despre fiecare proces
 * imita functia comenzii ps din linux
 */
#include <stdio.h> // Pentru printf, fprintf, perror, snprintf, sscanf, fgets
#include <dirent.h> // Pentru opendir, readdir, closedir
#include <stdlib.h> // Pentru EXIT_SUCCESS, EXIT_FAILURE
#include <string.h> // Pentru strncmp, strncpy
#include <ctype.h> // Pentru isdigit
#include <grp.h> // Pentru getgrgid
#include <sys/types.h> // Pentru pid_t, gid_t

#define LENGHT1 4 // Pentru a evita erorile de magic numbers in clang-tidy
#define LENGHT2 5 // Pentru a evita erorile de magic numbers in clang-tidy
#define LINE_SIZE 256 // Dimensiunea bufferului pentru citirea liniilor din fisier
#define PATH_SIZE 256 // Dimensiunea bufferului pentru calea catre fisierele din /proc
// Functie pentru a verifica daca un string reprezinta un numar intreg valid
int is_number(char *s)
{
    // Verificam daca stringul este NULL sau gol
    if (s == NULL || *s == '\0')
        return 0;
    // Parcurgem fiecare caracter din string si verificam daca este o cifra
    while (*s)
    {
        // daca un caracter nu este cifra returnam 0
        if (isdigit((unsigned char)*s) == 0)
            return 0;
        s++; // Trecem la urmatorul caracter
    }

    return 1;
}
// Functie pentru a afisa informatii despre un proces dat prin PID
void print_process(char *pid)
{
    char path[PATH_SIZE]; // Buffer pentru calea catre /proc/[pid]/status
    char line[LINE_SIZE]; // Buffer pentru citirea liniilor din fisier
    char name[LINE_SIZE]; // Numele procesului
    char group_name[LINE_SIZE];// Numele grupului procesului
    // Variabile pentru a stoca informatii despre proces
    int pid_num = -1;
    int ppid = -1;
    int uid = -1;
    int euid = -1;
    int gid = -1;
    int egid = -1;

    int result = 0; // Variabila pentru a stoca rezultatul snprintf 
    FILE *file = NULL; // Pointer pentru fisierul deschis
    struct group *grp = NULL; // Pointer pentru structura grup returnata de getgrgid
    // Verificam daca PID-ul este NULL
    if (pid == NULL){
        perror("eroare PID null");
        return;
    }
    // Construim calea catre fisierul /proc/[pid]/status
    result = snprintf(path, sizeof(path), "/proc/%s/status", pid);
    // Verificam daca snprintf a avut succes si daca rezultatul se incadreaza in dimensiunea bufferului
    if (result < 0 || result >= (int)sizeof(path))
    {
        if(fprintf(stderr, "Eroare la construirea caii pentru PID %s\n", pid) < 0) {
            perror("Eroare la afisarea mesajului de eroare");
        }
        return;
    }
    // Deschidem fisierul pentru citire
    file = fopen(path, "r");
    // Verificam daca fisierul a fost deschis cu succes
    if (file == NULL)
    {
        perror("eroare fopen");
        return;
    }
    // Citim fisierul linie cu linie si extragem informatiile necesare despre proces
    while (fgets(line, sizeof(line), file) != NULL)
    {
        // Cautam linia care incepe cu Name
        if (strncmp(line, "Name:", LENGHT2) == 0)
        {
            // Extragem numele procesului folosind sscanf
            if (sscanf(line, "Name:\t%255s", name) != 1)
            {
                if(fprintf(stderr, "Eroare la parsarea campului Name pentru PID %s\n", pid) < 0) {
                    perror("Eroare la afisarea mesajului de eroare");
                }
            }
        }
        // Cautam linia care incepe cu Pid
        else if (strncmp(line, "Pid:", LENGHT1) == 0)
        {
            // Extragem PID-ul procesului folosind sscanf
            if (sscanf(line, "Pid:\t%d", &pid_num) != 1)
            {
                if(fprintf(stderr, "Eroare la parsarea campului Pid pentru PID %s\n", pid) < 0) {
                    perror("Eroare la afisarea mesajului de eroare");
                }
            }
        }
        // Cautam linia care incepe cu PPid
        else if (strncmp(line, "PPid:", LENGHT2) == 0)
        {
            // Extragem PPID-ul procesului folosind sscanf
            if (sscanf(line, "PPid:\t%d", &ppid) != 1)
            {
                if(fprintf(stderr, "Eroare la parsarea campului PPid pentru PID %s\n", pid) < 0) {
                    perror("Eroare la afisarea mesajului de eroare");
                }
            }
        }
        // Cautam linia care incepe cu Uid
        else if (strncmp(line, "Uid:", LENGHT1) == 0)
        {
            // Extragem UID, EUID folosind sscanf
            if (sscanf(line, "Uid:\t%d\t%d", &uid, &euid) != 2)
            {
                if(fprintf(stderr, "Eroare la parsarea campului Uid pentru PID %s\n", pid) < 0) {
                    perror("Eroare la afisarea mesajului de eroare");
                }
            }
        }
        // Cautam linia care incepe cu Gid
        else if (strncmp(line, "Gid:", LENGHT1) == 0)
        {
            // Extragem GID, EGID folosind sscanf
            if (sscanf(line, "Gid:\t%d\t%d", &gid, &egid) != 2)
            {
                if(fprintf(stderr, "Eroare la parsarea campului Gid pentru PID %s\n", pid) < 0) {
                    perror("Eroare la afisarea mesajului de eroare");
                }
            }
        }
    }
    // Verificam daca a avut loc o eroare in timpul citirii fisierului
    if (ferror(file))
    {
        if(fprintf(stderr, "Eroare la citirea fisierului %s\n", path) < 0) {
            perror("Eroare la afisarea mesajului de eroare");
        }
    }
    // Inchidem fisierul si verificam daca a avut loc o eroare la inchidere
    if (fclose(file) != 0)
    {
        if(fprintf(stderr, "Eroare la inchiderea fisierului %s\n", path) < 0) {
            perror("Eroare la afisarea mesajului de eroare");
        }
    }
    // obtenim numele grupului folosind GID-ul procesului si functia getgrgid
    if (gid >= 0)
    {
        grp = getgrgid((gid_t)gid); // obtinem structura grup pentru GID-ul dat
        // Verificam daca getgrgid a avut succes
        if (grp != NULL)
        {
            //Verificam daca rezultatul snprintf se incadreaza in dimensiunea bufferului pentru numele grupului
            result = snprintf(group_name, sizeof(group_name), "%s", grp->gr_name);
            if (result < 0 || result >= (int)sizeof(group_name))
            {
                if(fprintf(stderr, "Eroare la copierea numelui grupului pentru PID %s\n", pid) < 0) {
                    perror("Eroare la afisarea mesajului de eroare");
                }
            }
        }
    }
    // Afisam informatiile despre proces la fel ca in exemplul de pe script
    printf("%-15s %-6d %-6d %-6d %-6d %-6d %-6d %-10s\n",
           name, pid_num, ppid, uid, euid, gid, egid, group_name);
}

int main(void)
{
    DIR *dir = NULL; // Pointer pentru directorul deschis
    struct dirent *entry = NULL; // Pointer pentru a stoca fiecare intrare din director

    dir = opendir("/proc"); // Deschidem directorul /proc pentru a citi informatii despre procese
    // Verificam daca opendir a avut succes
    if (dir == NULL)
    {
        perror("opendir");
        return EXIT_FAILURE;
    }
    // Afisam antetul tabelului cu informatii despre procese
    printf("%-15s %-6s %-6s %-6s %-6s %-6s %-6s %-10s\n",
           "NAME", "PID", "PPID", "UID", "EUID", "GID", "EGID", "GROUP");
    // Parcurgem fiecare intrare din directorul /proc
    while ((entry = readdir(dir)) != NULL)
    {
        // verificam daca numele intrarii reprezinta un numar intreg valid
        // daca nu, continuam cu urmatoarea intrare
        if (is_number(entry->d_name) == 0)
            continue;
        // daca este PID valid printam procesul
        print_process(entry->d_name);
    }
    // Verificam daca a avut loc o eroare in timpul inchiderii directorului
    if (closedir(dir) != 0)
    {
        perror("closedir");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
/*
gcc app2.c -o app2
clang-tidy app2.c -- -std=c17
2 warnings generated.
Suppressed 2 warnings (2 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well.
./app2
NAME            PID    PPID   UID    EUID   GID    EGID   GROUP
systemd         1      0      0      0      0      0      root
init-systemd(Ub 2      1      0      0      0      0      root
init            6      2      0      0      0      0      root
systemd-journal 42     1      0      0      0      0      root
systemd-udevd   89     1      0      0      0      0      root
systemd-resolve 113    1      991    991    991    991    systemd-resolve
systemd-timesyn 117    1      996    996    996    996    systemd-timesync
cron            154    1      0      0      0      0      root
dbus-daemon     155    1      101    101    101    101    messagebus
systemd-logind  168    1      0      0      0      0      root
rsyslogd        188    1      102    102    102    102    syslog
agetty          194    1      0      0      0      0      root
agetty          198    1      0      0      0      0      root
unattended-upgr 204    1      0      0      0      0      root
SessionLeader   294    2      0      0      0      0      root
Relay(301)      297    294    0      0      0      0      root
bash            301    297    1000   1000   1000   1000   darius
login           305    2      0      0      1000   1000   darius
systemd         352    1      1000   1000   1000   1000   darius
(sd-pam)        353    352    1000   1000   1000   1000   darius
bash            377    305    1000   1000   1000   1000   darius
SessionLeader   539    2      0      0      0      0      root
Relay(541)      540    539    0      0      0      0      root
sh              541    540    1000   1000   1000   1000   darius
sh              542    541    1000   1000   1000   1000   darius
sh              548    542    1000   1000   1000   1000   darius
node            552    548    1000   1000   1000   1000   darius
node            600    552    1000   1000   1000   1000   darius
node            622    552    1000   1000   1000   1000   darius
polkitd         5148   1      990    990    990    990    polkitd
node            17063  622    1000   1000   1000   1000   darius
SessionLeader   17520  2      0      0      0      0      root
Relay(17522)    17521  17520  0      0      0      0      root
node            17522  17521  1000   1000   1000   1000   darius
SessionLeader   17529  2      0      0      0      0      root
Relay(17531)    17530  17529  0      0      0      0      root
node            17531  17530  1000   1000   1000   1000   darius
script          25715  301    1000   1000   1000   1000   darius
bash            25716  25715  1000   1000   1000   1000   darius
app2            25784  25716  1000   1000   1000   1000   darius
*/