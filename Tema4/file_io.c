/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 4: file_io.c
 * Programul utilizeaza thread-uri pentru a citi si scrie date intre fisiere,
 * pentru a parcurge un director si a afisa informatii despre fisiere,
 * si pentru a crea o structura de directoare, fisiere si link-uri cu permisiuni specifice.
 */
#define _POSIX_C_SOURCE 200809L // activeaza functionalitati POSIX precum lstat si symlink, fara acest define avem erori clang-tidy

#include <stdio.h> // printf, perror, fgets
#include <stdlib.h> // malloc, free, EXIT_SUCCESS, EXIT_FAILURE
#include <string.h> // strlen, strcmp, strncpy, snprintf
#include <pthread.h> // pthread_create, pthread_join, pthread_t
#include <fcntl.h> // open, O_RDONLY, O_WRONLY, O_CREAT, O_TRUNC
#include <unistd.h> // read, write, close, symlink, link
#include <sys/types.h> // size_t, ssize_t, mode_t
#include <sys/stat.h> // stat, lstat, mkdir, struct stat, macro-uri pentru tipul fisierului si permisiuni
#include <dirent.h> // opendir, readdir, closedir, DIR, struct dirent
#include <time.h> // struct tm, localtime, strftime

#define MAX_NAME_LEN 128 // lungimea maxima pentru numele fisierului
#define MAX_PATH_LEN 256 // lungimea maxima pentru un path
#define MAX_THREADS 1024 // numarul maxim de thread-uri
#define MAX_TIME_LEN 64 // lungimea maxima pentru data 

#define PERM_WRITE 0644 // permisiuni pentru deschiderea fisierului de input

// definim permisiunile pentru crearea structurii de la cerinta 4 pentru a evita warning-urile de magic numbers din clang-tidy
#define PERM_D1 0005
#define PERM_D2 0006
#define PERM_D3 0532
#define PERM_F4 0714
#define PERM_F1 0007
#define PERM_F2 0004
#define PERM_F3 0003


#define PERM_STR_LEN 11 // lungimea maxima pentru string-ul care contine permisiunile file-urilor

// avem define-uri pentru fiecare pozitie din string-ul perm pentru a evita erorile de magic numbers
// index pentru tipul file-ului
#define PERM_TYPE_INDEX 0
// index-urile pentru partea de user
#define PERM_USER_READ_INDEX 1
#define PERM_USER_WRITE_INDEX 2
#define PERM_USER_EXEC_INDEX 3
// index-urile pentru partea de group
#define PERM_GROUP_READ_INDEX 4
#define PERM_GROUP_WRITE_INDEX 5
#define PERM_GROUP_EXEC_INDEX 6
// index-urile pentru partea de others
#define PERM_OTHER_READ_INDEX 7
#define PERM_OTHER_WRITE_INDEX 8
#define PERM_OTHER_EXEC_INDEX 9
// index pentru ultimul caracter
#define PERM_NULL_INDEX 10


// structurile sugerate in cerinta pentru a transmite informatii catre thread-uri
typedef struct {
    char *filePath;
    char *buffer;
    size_t size;
} inFile_t;

typedef struct {
    char *filePath;
    char *buffer;
    size_t size;
} outFile_t;

// strcutura pentru a transmite informatii despre fisierele din director catre thread-uri
typedef struct {
    char name[MAX_NAME_LEN];
    char fullPath[MAX_PATH_LEN];
} fileInfo_t;


// functie helper pentru a elimina newline-ul de la sfarsitul string-urilor citite cu fgets
void remove_newline(char *str)
{
    size_t len; // variabila pentru a stoca lungimea string-ului
    // verificam daca str este NULL si daca da, iesim din functie
    if (str == NULL) {
        return;
    }

    len = strlen(str); // calculam lungimea string-ului folosind strlen()
    // daca ultimul caracter este newline, il inlocuim cu null pentru a marca sfarsitul string-ului
    if (len > 0 && str[len - 1] == '\n') {
        str[len - 1] = '\0';
    }
}


// fucntie pentru citirea din fisier, returneaza numarul de bytes cititi sau 0 in caz de eroare
size_t myRead(char *path, char **buffer, size_t size)
{
    int fd; // variabila pentru file descriptor
    ssize_t bytes_read; // variabila pentru a stoca numarul de bytes cititi

    // verificam daca parametrii sunt validi si daca nu, returnam 0
    if (path == NULL || buffer == NULL || size == 0) {
        return 0;
    }
    // deschidem fisierul pentru citire folosind open() in modul read
    fd = open(path, O_RDONLY);
    // daca open a esuat, afisam eroarea si returnam 0
    if (fd < 0) {
        perror("eroare deschidere fisier");
        return 0;
    }
    // alocam memorie pentru buffer folosind malloc() in functie de dimensiunea specificata
    *buffer = malloc(size);
    // daca malloc a esuat, afisam eroarea, inchidem fisierul si returnam 0
    if (*buffer == NULL) {
        perror("eroare malloc");
        close(fd);
        return 0;
    }
    // citim din fisier folosind read() si stocam numarul de bytes cititi in variabila bytes_read
    bytes_read = read(fd, *buffer, size);
    // daca read a esuat, afisam eroarea, eliberam memoria alocata, inchidem fisierul si returnam 0
    if (bytes_read < 0) {
        perror("eroare citire fisier");
        free(*buffer);
        *buffer = NULL;
        close(fd);
        return 0;
    }
    // inchidem fisierul folosind close()
    close(fd);

    return (size_t)bytes_read; // returnam numarul de bytes cititi
    // functia read retrurneaza un tip ssize_t care poate fi negativ in caz de eroare, de aceea facem cast la size_t pentru a returna numarul de bytes cititi
}


// functie pentru scrierea in fisier, returneaza numarul de bytes scrisi sau 0 in caz de eroare
size_t myWrite(char *path, char *buffer, size_t size)
{
    int fd; // variabila pentru file descriptor
    ssize_t bytes_written; // variabila pentru a stoca numarul de bytes scrisi
    // verificam daca parametrii sunt validi si daca nu, returnam 0
    if (path == NULL || buffer == NULL || size == 0) {
        return 0;
    }
    // deschidem fisierul pentru scriere folosind open() 
    // folosim flag-urile O_WRONLY, O_CREAT si O_TRUNC pentru a crea fisierul daca nu exista sau a sterge continutul daca exista deja
    fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, PERM_WRITE);
    // daca open a esuat, afisam eroarea si returnam 0
    if (fd < 0) {
        perror("eroare deschidere fisier");
        return 0;
    }
    // scriem in fisier folosind write() si stocam numarul de bytes scrisi in variabila bytes_written
    bytes_written = write(fd, buffer, size);
    // daca write a esuat, afisam eroarea, inchidem fisierul si returnam 0
    if (bytes_written < 0) {
        perror("eroare scriere fisier");
        close(fd);
        return 0;
    }
    // inchidem fisierul folosind close()
    close(fd);

    return (size_t)bytes_written; // returnam numarul de bytes scrisi
    // functia write retrurneaza un tip ssize_t care poate fi negativ in caz de eroare, de aceea facem cast la size_t pentru a returna numarul de bytes scrisi
}


// functie pentru thread-ul de citire
// primeste un pointer catre structura inFile_t, apeleaza functia myRead si afiseaza informatii despre citire
void *inThread(void *arg)
{
    inFile_t *file; // variabila pentru a stoca pointerul catre structura inFile_t primita ca argument
    size_t bytes_read; // variabila pentru a stoca numarul de bytes cititi

    file = (inFile_t *)arg; // facem cast la void* pentru a obtine pointerul catre structura inFile_t
    // apelam functia myRead cu parametrii din structura inFile_t si stocam numarul de bytes cititi in variabila bytes_read
    bytes_read = myRead(file->filePath, &file->buffer, file->size);
    // actualizam campul size din structura inFile_t cu numarul de bytes cititi
    file->size = bytes_read;

    // afisam informatii despre citire
    printf("\n[thr1] Citire terminata\n");
    printf("Fisier: %s\n", file->filePath);
    printf("Bytes cititi: %zu\n", file->size);

    return file; // returnam pointerul catre structura inFile_t pentru a putea fi folosit in thread-ul de scriere
}


// functie pentru thread-ul de scriere
// primeste un pointer catre structura outFile_t, apeleaza functia myWrite si afiseaza informatii despre scriere
void *outThread(void *arg)
{
    outFile_t *file; // variabila pentru a stoca pointerul catre structura outFile_t primita ca argument
    size_t bytes_written; // variabila pentru a stoca numarul de bytes scrisi

    file = (outFile_t *)arg; // facem cast la void* pentru a obtine pointerul catre structura outFile_t
    // apelam functia myWrite cu parametrii din structura outFile_t si stocam numarul de bytes scrisi in variabila bytes_written
    bytes_written = myWrite(file->filePath, file->buffer, file->size);
    // afisam informatii despre scriere
    printf("\n[thr2] Scriere terminata\n");
    printf("Fisier: %s\n", file->filePath);
    printf("Bytes scrisi: %zu\n", bytes_written);

    return file; // returnam pointerul catre structura outFile_t pentru a putea fi folosit daca este necesar
}

// functia construieste un string cu permisiunile fisierului, similar cu afisarea din comanda "ls -l".
// ex rezultat: -rwxr-xr-- sau drwx------
void get_permissions(mode_t mode, char *perm)
{
    // determinam tipul de fisier: d = director, l = symbolic link, - = fisier obisnuit
    // stocam rezultatul pe pozitia 0 din perm
    if (S_ISDIR(mode))
    {
        perm[PERM_TYPE_INDEX] = 'd';
    }
    else if (S_ISLNK(mode))
    {
        perm[PERM_TYPE_INDEX] = 'l';
    }
    else
    {
        perm[PERM_TYPE_INDEX] = '-';
    }


    // permisiuni pentru owner
    // verificam daca r este prezent si daca da il scriem in perm, altfel punem -
    if (mode & S_IRUSR)
    {
        perm[PERM_USER_READ_INDEX] = 'r';
    }
    else
    {
        perm[PERM_USER_READ_INDEX] = '-';
    }
    // verificam daca w este prezent si daca da il scriem in perm, altfel punem -
    if (mode & S_IWUSR)
    {
        perm[PERM_USER_WRITE_INDEX] = 'w';
    }
    else
    {
        perm[PERM_USER_WRITE_INDEX] = '-';
    }
    // verificam daca x este prezent si daca da il scriem in perm, altfel punem -
    if (mode & S_IXUSR)
    {
        perm[PERM_USER_EXEC_INDEX] = 'x';
    }
    else
    {
        perm[PERM_USER_EXEC_INDEX] = '-';
    }


    // permisiuni pentru group 
    // verificam daca r este prezent si daca da il scriem in perm, altfel punem -
    if (mode & S_IRGRP)
    {
        perm[PERM_GROUP_READ_INDEX] = 'r';
    }
    else
    {
        perm[PERM_GROUP_READ_INDEX] = '-';
    }
    // verificam daca w este prezent si daca da il scriem in perm, altfel punem -
    if (mode & S_IWGRP)
    {
        perm[PERM_GROUP_WRITE_INDEX] = 'w';
    }
    else
    {
        perm[PERM_GROUP_WRITE_INDEX] = '-';
    }
    // verificam daca s este prezent si daca da il scriem in perm, altfel punem -
    if (mode & S_IXGRP)
    {
        perm[PERM_GROUP_EXEC_INDEX] = 'x';
    }
    else
    {
        perm[PERM_GROUP_EXEC_INDEX] = '-';
    }


    // permisiuni pentru others
    // verificam daca r este prezent si daca da il scriem in perm, altfel punem -
    if (mode & S_IROTH)
    {
        perm[PERM_OTHER_READ_INDEX] = 'r';
    }
    else
    {
        perm[PERM_OTHER_READ_INDEX] = '-';
    }
    // verificam daca w este prezent si daca da il scriem in perm, altfel punem -
    if (mode & S_IWOTH)
    {
        perm[PERM_OTHER_WRITE_INDEX] = 'w';
    }
    else
    {
        perm[PERM_OTHER_WRITE_INDEX] = '-';
    }
    // verificam daca x este prezent si daca da il scriem in perm, altfel punem -
    if (mode & S_IXOTH)
    {
        perm[PERM_OTHER_EXEC_INDEX] = 'x';
    }
    else
    {
        perm[PERM_OTHER_EXEC_INDEX] = '-';
    }


    // setam ultimul caracter pentru perm la null terminator
    perm[PERM_NULL_INDEX] = '\0';
}


// functie care returneaza tipul file-ului sub forma de string pe baza campului st_mode
const char *get_file_type(mode_t mode)
{
    // verificam daca este fisier obisnuit
    if (S_ISREG(mode)) 
        return "regular file";
    // verificam daca este director
    if (S_ISDIR(mode)) 
        return "directory";
    // verificam daca este symlink
    if (S_ISLNK(mode))
        return "symlink";
    // daca nu este unul din cele trei returnam other
    return "other";
}



//functie care va fi executata de fiecare thread asociat unui fisier gasit in director.
//vom face cast argumentului primit la o structura de tip fileInfo_t, care contine: numele fisierului si path-ul complet catre fisier
//in interiorul functiei se obtin informatii despre fisier folosind lstat(), apoi se afiseaza detalii despre file
void *fileThread(void *arg)
{
    fileInfo_t *file; // pointer la structura care va contine informatii despre fisier
    struct stat st; // structura in care vor fi salvate informatii despre fisier

    char perm[PERM_STR_LEN]; // string pentru permisiuni

    char atimeStr[MAX_TIME_LEN]; // string unde vom scrie data ultimei accesari 
    char mtimeStr[MAX_TIME_LEN]; // string unde vom scrie data ultimei modificari

    struct tm *tm_info; // structura folosita pentru conversia timpului

    file = (fileInfo_t *)arg; // face conversia argumentului primit de la void* la fileInfo_t*
    // obtinem informatii despre fisier folosind path-ul complet
    // se foloseste lstat() pentru a putea identifica corect si link-urile simbolice.
    // daca acesta esueaza, afisam o eroare si eliberam memoria pentru file
    if (lstat(file->fullPath, &st) < 0) {
        perror("stat");
        free(file);
        return NULL;
    }
    // construieste string-ul cu permisiunile fisierului
    get_permissions(st.st_mode, perm);
    // converteste timpul ultimei accesari din format numeric intr-un string
    tm_info = localtime(&st.st_atime);
    if(strftime(atimeStr, sizeof(atimeStr), "%Y-%m-%d %H:%M:%S", tm_info) == 0){
        perror("strftime");
    }
    // converteste timpul ultimei modificari din format numeric intr-un string
    tm_info = localtime(&st.st_mtime);
    if(strftime(mtimeStr, sizeof(mtimeStr), "%Y-%m-%d %H:%M:%S", tm_info) == 0){
        perror("strftime");
    }
    // afiseaza informatiile despre fisierul curent
    printf("\n--- fisier gasit ---\n");

    printf("nume: %s\n", file->name);
    // path-ul complet
    printf("path: %s\n", file->fullPath);
    // tipul fisierului
    printf("tip: %s\n", get_file_type(st.st_mode));

    printf("size: %ld bytes\n", (long)st.st_size);

    printf("inode: %ld\n", (long)st.st_ino);

    printf("permisiuni: %s\n", perm);

    printf("hard links: %ld\n", (long)st.st_nlink);

    printf("ultima accesare: %s\n", atimeStr);

    printf("ultima modificare: %s\n", mtimeStr);

    free(file); // eliberam memoria alocata pt structura

    return NULL;
}


//functie care parcurge directorul primit ca argument si creeaza cate un thread pentru fiecare fisier gasit.
size_t startDirectoryThreads(const char *dirPath, pthread_t *threads)
{
    DIR *dir; // pointer catre director

    struct dirent *entry; // structura folosita pentru citirea intrarilor din director

    size_t count = 0; // contor pt numarul de thread-uri

    dir = opendir(dirPath); // deschidem directorul folosind opendir()
    // daca opendir returneaza null, afisam o eroare
    if (dir == NULL) {
        perror("opendir");
        return 0;
    }

    entry = readdir(dir); // citim primul file din director
    // parcurgem toate file-urile din director
    while (entry != NULL) {

        fileInfo_t *info; // structura care va fi trimisa catre thread
        // ignoram intrarile speciale "." (directorul curent) si ".." (directorul parinte)
        // daca nu le sarim, am incerca sa procesam directorul curent sau sa urcam in parinte
        // citim urmatoarea intrare din director si continuam
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            entry = readdir(dir);
            continue;
        }

        info = malloc(sizeof(fileInfo_t)); // alocam memorie pentru structura care contine informatiile fisierului
        // verificam daca alocarea a functionat, altfel afisam o eroare
        if (info == NULL) {
            perror("malloc");
            break;
        }
        // copiem numele fisierului din strcutra dirent
        strncpy(info->name, entry->d_name, sizeof(info->name)); 
        // construim path-ul complet al fisierului, concatenand path-ul directorului cu numele fisierului folosind snprintf()
        // daca snprintf returneaza o valoare negativa, afisam o eroare, eliberam memoria si inchidem directorul
        if(snprintf(info->fullPath, sizeof(info->fullPath), "%s/%s", dirPath, entry->d_name) < 0){
            perror("snprintf");
            free(info);
            closedir(dir);
            return count;
        }
        // cream un thread care va procesa fisierul curent folosind functia fileThread
        if (pthread_create(&threads[count], NULL, fileThread, info) != 0) {
            perror("pthread_create");
            free(info);
            continue;
        }

        count++; // creste nr de thread-uri create
        
        entry = readdir(dir); // citim urmatorul file din director
    }
    // inchidem directorul
    if(closedir(dir) < 0){
        perror("closedir");
    } 

    return count; // returnam numarul de thread-uri create
}

// functie pentru a crea structura de fisiere si directoare necesara pentru cerinta 4
int createRequiredStructure()
{
    int fd; // variabila pentru file descriptor

    // cream structura de directoare folosind mkdir() cu permisiunile specificate
    // conversia permisiunilor rwx in octal se face dupa urmatorul model: r = 4, w = 2, x = 1, iar valorile de aduna
    // de exemplu, rwx = 4+2+1 = 7, rw- = 4+2 = 6, --x = 1
    // structura completa este owner | group | others
    // spre exemplu, pentru drwxr-xr-- ignoram d-ul (d = directory) si ramanem cu rwxr-xr-- care se imparte in treci grupuri
    // rwx = 7 , r-x = 5, r-- = 4, deci rwxr-xr-- = 0754
    // cream d1 cu permisiuni ------r-x 
    if (mkdir("d1", PERM_D1) < 0) {
       perror("mkdir d1");
        return -1;
    }
    // cream d1/d2 cu permisiuni ------rw-
    if (mkdir("d1/d2", PERM_D2) < 0) {
        perror("mkdir d1/d2");
        return -1;
    }
    // cream d1/d2/d3 cu permisiuni r-x-wx-w-
    if (mkdir("d1/d2/d3", PERM_D3) < 0) {
        perror("mkdir d1/d2/d3");
        return -1;
    }
    // cream fisierul d1/d2/d3/f4 cu permisiuni rwx--xr--
    fd = open("d1/d2/d3/f4", O_WRONLY | O_CREAT | O_TRUNC, PERM_F4);
    // daca open esueaza, afisam o eroare
    if (fd < 0) {
        perror("open d1/d2/d3/f4");
        return -1;
    }
    // inchidem fisierul dupa creare si daca close esueaza, afisam o eroare
    if (close(fd) < 0) {
        perror("close d1/d2/d3/f4");
        return -1;
    }
    // cream fisierul d1/d2/f1 cu permisiuni ------rwx
    fd = open("d1/d2/f1", O_WRONLY | O_CREAT | O_TRUNC, PERM_F1);
    // daca open esueaza, afisam o eroare
    if (fd < 0) {
        perror("open d1/d2/f1");
        return -1;
    }
    // inchidem fisierul dupa creare si daca close esueaza, afisam o eroare
    if (close(fd) < 0) {
        perror("close d1/d2/f1");
        return -1;
    }
    // cream fisierul d1/f2 cu permisuni ------r--
    fd = open("d1/f2", O_WRONLY | O_CREAT | O_TRUNC, PERM_F2);
    // daca open esueaza, afisam o eroare
    if (fd < 0) {
        perror("open d1/f2");
        return -1;
    }
    // inchidem fisierul dupa creare si daca close esueaza, afisam o eroare
    if (close(fd) < 0) {
        perror("close d1/f2");
        return -1;
    }
    // cream fisierul d1/f3 cu permisuni -------wx
    fd = open("d1/f3", O_WRONLY | O_CREAT | O_TRUNC, PERM_F3);
    // daca open esueaza, afisam o eroare
    if (fd < 0) {
        perror("open d1/f3");
        return -1;
    }
    // inchidem fisierul dupa creare si daca close esueaza, afisam o eroare
    if (close(fd) < 0) {
        perror("close d1/f3");
        return -1;
    }
    // cream soft link-ul dintre d2/f1 si d1/f4, d1/f4 pointeaza catre d1/d2/f1
    if (symlink("d2/f1", "d1/f4") < 0) {
        perror("symlink d1/f4");
        return -1;
    }
    // cream hard link-ul dintre d2/f1 si d1/f5, d1/f5 refera acelasi inode ca si d2/f1
    if (link("d1/d2/f1", "d1/f5") < 0) {
        perror("link d1/f5");
        return -1;
    }

    return 0;
}

int main()
{
    char inputPath[MAX_PATH_LEN]; // variabila care va stoca calea catre fisierul de intrare

    char outputPath[MAX_PATH_LEN]; // variabila care va stoca calea catre fisierul de iesire

    char dirPath[MAX_PATH_LEN]; // variabila care va stoca calea catre director

    size_t bytesToRead; // variabila care va stoca numarul de bytes ce trebuie cititi din fisierul de intrare

    pthread_t thr1; // primul thread, de citire

    pthread_t thr2; // al doilea thread, de scriere

    pthread_t fileThreads[MAX_THREADS]; // thread-urile pentru file-urile din director

    size_t fileThreadCount; // variabila ce va stoca nr de thread-uri 

    inFile_t inFile; // structura folosita pt a trimite datele catre thread-ul de citire

    outFile_t outFile; // structura folosita pt a trimite datele catre thread-ul de scriere

    inFile_t *readResult; // pointer la structura returnata de thread-ul de citire


    // citim fisierul sursa de la tastatura
    printf("fisier sursa: ");
    // daca fgets esueaza, afisam o eroare
    if(fgets(inputPath, sizeof(inputPath), stdin) < 0){
        perror("fgets");
        return EXIT_FAILURE;
    }
    // eliminam newline-ul citit de fgets
    remove_newline(inputPath);


    // citim de la tastatura numarul de bytes care trebui cititi
    printf("bytes de citit: ");
    if (scanf("%zu", &bytesToRead) != 1){
        printf("eroare la citirea numarului de bytes\n");
        return EXIT_FAILURE;
    }
    // eliminam newline-ul ramas in buffer dupa scanf
    if (getchar() == EOF){
        printf("eroare la citirea newline\n");
        return EXIT_FAILURE;
    }


    // citim fisierul destinatie de la tastatura
    printf("fisier destinatie: ");
    // daca fgets esueaza, afisam o eroare
    if(fgets(outputPath, sizeof(outputPath), stdin) < 0){
        perror("fgets");
        return EXIT_FAILURE;
    }
    // eliminam newline-ul citit de fgets
    remove_newline(outputPath);


    // cititm de la tastatura directorul care trebuie parcurs
    printf("director de parcurs: ");
    // daca fgets esueaza, afisam o eroare
    if(fgets(dirPath, sizeof(dirPath), stdin) < 0){
        perror("fgets");
        return EXIT_FAILURE;
    }
    // eliminam newline-ul citit de fgets
    remove_newline(dirPath);

    // initializam structura pentru thread-ul de citire
    inFile.filePath = inputPath;
    inFile.buffer = NULL;
    inFile.size = bytesToRead;

    // cream primul thread care va executa functia inThread pentru citire
    if (pthread_create(&thr1, NULL, inThread, &inFile) != 0){
        perror("pthread_create thr1");
        return EXIT_FAILURE;
    }

    // pornim thread-uri separate pentru fiecare fisier gasit in directorul dat
    // numarul de thread-uri create il stocam in fileThreadCount
    fileThreadCount = startDirectoryThreads(dirPath, fileThreads);

    // asteptam terminarea thread-ului de citire
    // readResult va pointa catre structura inFile returnata de thread
    if (pthread_join(thr1, (void**)&readResult) != 0){
        perror("pthread_join thr1");
        return EXIT_FAILURE;
    }

    // initializam structura pentru thread-ul de scriere
    outFile.filePath = outputPath;
    outFile.buffer = readResult->buffer;
    outFile.size = readResult->size;

    // cream al doilea thread, care va executa outThread pentru scriere
    if (pthread_create(&thr2, NULL, outThread, &outFile) != 0){
        perror("pthread_create thr2");
        free(readResult->buffer);
        return EXIT_FAILURE;
    }

    // asteptam terminarea thread-ului de scriere
    if (pthread_join(thr2, NULL) != 0){
        perror("pthread_join thr2");
    }

    // asteptam terminarea thread-urilor create pt fisierele din director
    for (int i = 0; i < fileThreadCount; i++) {
        if (pthread_join(fileThreads[i], NULL) != 0){
            perror("pthread_join fileThread");
        }
    }
    // eliberam memoria alocata dinamic pentru buffer-ul citit din fisier
    free(readResult->buffer);

    // cream structura pentru cerinta 4, daca esueaza afisam un mesaj de eroare
    if (createRequiredStructure() == 0) {
        printf("Structura pentru cerinta 4 a fost creata cu succes.\n");
    } else {
        printf("Eroare la cerinta 4.\n");
    }   

    return 0;
}
/*

clang-tidy file_io.c -- -std=c17
6 warnings generated.
Suppressed 6 warnings (6 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well.

./file
fisier sursa: input.txt
bytes de citit: 100
fisier destinatie: ouput.txt
director de parcurs: .

[thr1] Citire terminata
Fisier: input.txt
Bytes cititi: 100

--- fisier gasit ---
nume: file
path: ./file
tip: regular file
size: 21624 bytes
inode: 20829148276595884
permisiuni: -rwxrwxrwx
hard links: 1
ultima accesare: 2026-03-29 12:57:17
ultima modificare: 2026-03-29 12:57:17

--- fisier gasit ---
nume: .clang-tidy
path: ./.clang-tidy
tip: regular file
size: 640 bytes
inode: 30962247438628179
permisiuni: -rwxrwxrwx
hard links: 1
ultima accesare: 2026-03-28 14:41:49
ultima modificare: 2026-03-28 14:41:49

--- fisier gasit ---
nume: file_io.c
path: ./file_io.c
tip: regular file
size: 24090 bytes
inode: 60235645016128118
permisiuni: -rwxrwxrwx
hard links: 1
ultima accesare: 2026-03-29 12:54:43
eroare deschidere fisier: Permission denied
ultima modificare: 2026-03-29 12:54:42

[thr2] Scriere terminata
Fisier: ouput.txt
Bytes scrisi: 100

--- fisier gasit ---
nume: input.txt
path: ./input.txt
tip: regular file
size: 348 bytes
inode: 6755399441257705
permisiuni: -rwxrwxrwx
hard links: 1
ultima accesare: 2026-03-27 16:34:41
ultima modificare: 2026-03-27 16:34:40

--- fisier gasit ---
nume: ouput.txt
path: ./ouput.txt
tip: regular file
size: 100 bytes
inode: 8725724278239221
permisiuni: -r-xr-xr-x
hard links: 1
ultima accesare: 2026-03-28 14:51:13
ultima modificare: 2026-03-28 14:51:12

--- fisier gasit ---
nume: output.txt
path: ./output.txt
tip: regular file
size: 100 bytes
inode: 10414574138452360
permisiuni: -rwxrwxrwx
hard links: 1
ultima accesare: 2026-03-29 12:56:55
ultima modificare: 2026-03-29 12:56:54
Structura pentru cerinta 4 a fost creata cu succes.

cat input.txt
Cerinte. Pentru aceasta tema, veti realiza o mini aplicatie interactiva, pe baza careia veti putea gestiona lucrul cu fisierele. Preluati, la fiecare pas, interactiv, de la STDIN, informatii legate de: fisierul din care doriti sa cititi datele, cati bytes doriti sa cititi din acesta, si destinatia fisierului in care doriti sa realizati scrierea.

cat output.txt
Cerinte. Pentru aceasta tema, veti realiza o mini aplicatie interactiva, pe baza careia veti putea g

tree .
.
├── d1
│   ├── d2
│   │   ├── d3
│   │   │   └── f4
│   │   └── f1
│   ├── f2
│   ├── f3
│   ├── f4 -> d2/f1
│   └── f5
├── file
├── file_io.c
├── input.txt
├── ouput.txt
└── output.txt

4 directories, 11 files

ls -li d1
total 0
28428972647922233 drwxrwxrwx 1 darius darius 4096 Mar 29 12:57 d2
12384898975418974 -r-xr-xr-x 1 darius darius    0 Mar 29 12:57 f2
14073748835682921 -r-xr-xr-x 1 darius darius    0 Mar 29 12:57 f3
20829148276738708 lrwxrwxrwx 1 darius darius    5 Mar 29 12:57 f4 -> d2/f1
20266198323315809 -r-xr-xr-x 2 darius darius    0 Mar 29 12:57 f5

ls -li d1/d2
total 0
20266198323314954 drwxrwxrwx 1 darius darius 4096 Mar 29 12:57 d3
20266198323315809 -r-xr-xr-x 2 darius darius    0 Mar 29 12:57 f1
*/