/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 9: main.c
 * Programul foloseste 5 thread-uri care lucreaza pe fisiere .txt. Cozile transfera fisierele intre etapele de cautare, preprocesare si calcul.
 * Mutex-urile protejeaza datele partajate intre thread-uri. Semafoarele anunta cate elemente sunt disponibile intr-o coada. 
 * Bariera face ca toate thread-urile sa inceapa lucrul in acelasi timp.
 */
#define _POSIX_C_SOURCE 200809L

#include <ctype.h>      // isspace si isalnum pentru verificarea caracterelor
#include <dirent.h>     // opendir, readdir si closedir pentru parcurgerea directoarelor
#include <errno.h>      // errno si EINTR pentru tratarea erorilor de sistem
#include <pthread.h>    // pthread_create, mutex-uri, conditii si bariere
#include <semaphore.h>  // sem_init, sem_wait si sem_post pentru cozi sincronizate
#include <signal.h>     // sigaction si pthread_kill pentru semnale
#include <stdbool.h>    // tipul bool si valorile true/false
#include <stdio.h>      // FILE, fopen, fgets, printf, perror
#include <stdlib.h>     // calloc, free, rand, srand, EXIT_SUCCESS
#include <string.h>     // strlen, strcmp, strcpy, strdup, memset
#include <sys/stat.h>   // lstat, S_ISDIR si S_ISREG pentru informatii despre fisiere
#include <time.h>       // time pentru initializarea generatorului rand
#include <unistd.h>     // getpid si sleep


#define THREAD_COUNT 5 // numarul total de thread-uri folosite in program
#define PATH_BUFFER_SIZE 4096 // dimensiunea maxima a unei cai de fisier, folosita pentru construirea cailor complete
#define LINE_BUFFER_SIZE 2048 // dimensiunea maxima a unei linii citite dintr-un fisier, folosita pentru preprocesare si calcul
#define WORD_BUFFER_SIZE 256 // dimensiunea maxima a unui cuvant, folosita pentru gasirea celui mai lung cuvant
#define TEMP_NAME_SIZE 256 // dimensiunea maxima a numelui unui fisier temporar, folosita pentru a construi calea fisierului preprocesat
#define MAX_CONSUMERS_TO_WAKE 8 // numarul maxim de consumatori care pot fi treziti cand se inchide o coada, pentru a evita blocarea thread-urilor in sem_wait dupa oprirea programului
#define FILE_EXTENSION ".txt" // extensia fisierelor care sunt procesate
#define FILE_EXTENSION_LENGTH 4 // lungimea extensiei pentru verificarea cailor de fisiere

// stop_requested devine 1 cand se primeste Ctrl+C sau SIGTERM.
static volatile sig_atomic_t stop_requested = 0;

// start_barrier sincronizeaza pornirea celor 5 thread-uri.
static pthread_barrier_t start_barrier;

// Structuri folosite pentru cozile de fisiere.

typedef struct QueueNode {
    char *original_path; // calea fisierului original
    char *processed_path; // calea fisierului temporar preprocesat
    struct QueueNode *next;  // urmatorul nod din coada
} QueueNode;

typedef struct FileQueue {
    QueueNode *head; // primul nod din coada
    QueueNode *tail; // ultimul nod din coada
    int closed; // 1 inseamna ca nu se mai adauga elemente
    int waiting_consumers; // cati consumatori asteapta elemente
    pthread_mutex_t mutex; // protejeaza accesul la coada
    pthread_cond_t cond; // anunta schimbari in starea cozii
    sem_t items_sem; // numarul de elemente disponibile in coada
} FileQueue;

// Rezultat pentru thread-ul care numara cuvintele.

typedef struct WordCountEntry {
    char *path; // fisierul analizat
    long word_count; // numarul de cuvinte gasite
    struct WordCountEntry *next; // urmatorul rezultat
} WordCountEntry;

// Rezultat pentru thread-ul care calculeaza media lungimii liniilor.

typedef struct AverageEntry {
    char *path; // fisierul analizat
    double average_line_length; // media caracterelor pe linie
    struct AverageEntry *next; // urmatorul rezultat
} AverageEntry;

// Rezultat pentru thread-ul care cauta cel mai lung cuvant.

typedef struct LongestWordEntry {
    char *path; // fisierul analizat
    char *word; // cel mai lung cuvant gasit
    size_t length; // lungimea cuvantului
    struct LongestWordEntry *next; // urmatorul rezultat
    struct LongestWordEntry *prev; // rezultatul anterior
} LongestWordEntry;

typedef struct SharedData {
    char start_directory[PATH_BUFFER_SIZE]; // directorul de unde porneste cautarea

    FileQueue found_for_preprocess; // fisiere gasite pentru preprocesare
    FileQueue found_for_longest; // fisiere originale pentru cuvantul maxim
    FileQueue processed_for_words; // fisiere preprocesate pentru numarare
    FileQueue processed_for_average; // fisiere preprocesate pentru medie

    WordCountEntry *word_counts; // lista sortata descrescator dupa cuvinte
    AverageEntry *averages; // lista sortata crescator dupa medie
    LongestWordEntry *longest_words; // lista cu cele mai lungi cuvinte

    pthread_mutex_t word_count_mutex; // protejeaza lista word_counts
    pthread_mutex_t average_mutex; // protejeaza lista averages
    pthread_mutex_t longest_mutex; // protejeaza lista longest_words

    pthread_mutex_t done_mutex; // protejeaza finished_threads
    pthread_cond_t done_cond; // anunta main cand un thread termina
    int finished_threads; // cate thread-uri au terminat
} SharedData;

// Functii ajutatoare.

// handle_signal marcheaza faptul ca programul trebuie sa se opreasca.
static void handle_signal(int signal_number) {
    (void)signal_number;
    stop_requested = 1;
}

// duplicate_string copiaza un sir folosind strdup.
static char *duplicate_string(const char *text) {
    char *copy = strdup(text);
    if (copy == NULL) {
        perror("strdup");
    }
    return copy;
}

// safe_fprintf scrie un mesaj si intoarce -1 daca fprintf esueaza.
static int safe_fprintf(FILE *stream, const char *message) {
    int result = fprintf(stream, "%s", message); // NOLINT(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
    if (result < 0) {
        return -1;
    }
    return 0;
}

// has_txt_extension verifica daca o cale se termina cu extensia .txt.
static bool has_txt_extension(const char *path) {
    size_t length = strlen(path);
    if (length < FILE_EXTENSION_LENGTH) {
        return false;
    }

    return strcmp(path + length - FILE_EXTENSION_LENGTH, FILE_EXTENSION) == 0;
}

// line_is_empty_or_spaces verifica daca o linie are doar spatii sau caractere newline.
static bool line_is_empty_or_spaces(const char *line) {
    size_t i = 0;

    while (line[i] != '\0') {
        if (!isspace((unsigned char)line[i])) {
            return false;
        }
        i++;
    }

    return true;
}

// remove_newline elimina caracterele \n si \r de la finalul unui sir.
static void remove_newline(char *text) {
    size_t length = strlen(text);
    while (length > 0 && (text[length - 1] == '\n' || text[length - 1] == '\r')) {
        text[length - 1] = '\0';
        length--;
    }
}

// Functii pentru coada sincronizata.

// queue_init initializeaza o coada goala si mecanismele ei de sincronizare.
static int queue_init(FileQueue *queue) {
    queue->head = NULL;
    queue->tail = NULL;
    queue->closed = 0;
    queue->waiting_consumers = 0;

    if (pthread_mutex_init(&queue->mutex, NULL) != 0) {
        return -1;
    }
    if (pthread_cond_init(&queue->cond, NULL) != 0) {
        return -1;
    }
    if (sem_init(&queue->items_sem, 0, 0) != 0) {
        return -1;
    }

    return 0;
}

// queue_destroy elibereaza nodurile ramase si distruge mutex-ul, conditia si semaforul.
static void queue_destroy(FileQueue *queue) {
    QueueNode *current = queue->head;

    while (current != NULL) {
        QueueNode *next = current->next;
        free(current->original_path);
        free(current->processed_path);
        free(current);
        current = next;
    }

    (void)sem_destroy(&queue->items_sem);
    (void)pthread_cond_destroy(&queue->cond);
    (void)pthread_mutex_destroy(&queue->mutex);
}

// queue_push adauga un fisier in coada si anunta consumatorii.
static int queue_push(FileQueue *queue, const char *original_path, const char *processed_path) {
    QueueNode *node = calloc(1, sizeof(*node));
    if (node == NULL) {
        perror("calloc");
        return -1;
    }

    node->original_path = duplicate_string(original_path);
    if (node->original_path == NULL) {
        free(node);
        return -1;
    }

    if (processed_path != NULL) {
        node->processed_path = duplicate_string(processed_path);
        if (node->processed_path == NULL) {
            free(node->original_path);
            free(node);
            return -1;
        }
    }

    if (pthread_mutex_lock(&queue->mutex) != 0) {
        free(node->original_path);
        free(node->processed_path);
        free(node);
        return -1;
    }

    if (queue->closed != 0) {
        (void)pthread_mutex_unlock(&queue->mutex);
        free(node->original_path);
        free(node->processed_path);
        free(node);
        return -1;
    }

    if (queue->tail == NULL) {
        queue->head = node;
        queue->tail = node;
    } else {
        queue->tail->next = node;
        queue->tail = node;
    }

    // sem_post creste semaforul deoarece exista un element nou disponibil.
    if (sem_post(&queue->items_sem) != 0) {
        perror("sem_post");
    }

    pthread_cond_signal(&queue->cond);
    (void)pthread_mutex_unlock(&queue->mutex);
    return 0;
}

// queue_pop scoate primul element din coada sau intoarce NULL daca s-a inchis coada.
static QueueNode *queue_pop(FileQueue *queue) {
    while (stop_requested == 0) {
        if (pthread_mutex_lock(&queue->mutex) != 0) {
            return NULL;
        }

        if (queue->closed != 0 && queue->head == NULL) {
            (void)pthread_mutex_unlock(&queue->mutex);
            return NULL;
        }

        queue->waiting_consumers++;
        (void)pthread_mutex_unlock(&queue->mutex);

        // sem_wait blocheaza thread-ul pana cand exista macar un element in coada.
        if (sem_wait(&queue->items_sem) != 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("sem_wait");
            return NULL;
        }

        if (pthread_mutex_lock(&queue->mutex) != 0) {
            return NULL;
        }
        queue->waiting_consumers--;

        if (queue->head == NULL) {
            (void)pthread_mutex_unlock(&queue->mutex);
            continue;
        }

        QueueNode *node = queue->head;
        queue->head = queue->head->next;
        if (queue->head == NULL) {
            queue->tail = NULL;
        }
        node->next = NULL;

        pthread_cond_broadcast(&queue->cond);
        (void)pthread_mutex_unlock(&queue->mutex);
        return node;
    }

    return NULL;
}

// queue_close marcheaza o coada ca inchisa si trezeste consumatorii blocati.
static void queue_close(FileQueue *queue) {
    if (pthread_mutex_lock(&queue->mutex) != 0) {
        return;
    }

    queue->closed = 1;
    pthread_cond_broadcast(&queue->cond);
    (void)pthread_mutex_unlock(&queue->mutex);

    // Trezim eventualii consumatori blocati in sem_wait.
    for (int i = 0; i < MAX_CONSUMERS_TO_WAKE; i++) {
        (void)sem_post(&queue->items_sem);
    }
}

// free_queue_node elibereaza memoria pentru un nod scos din coada.
static void free_queue_node(QueueNode *node) {
    if (node == NULL) {
        return;
    }

    free(node->original_path);
    free(node->processed_path);
    free(node);
}

// Functii care insereaza rezultatele in liste sortate.

// insert_word_count_sorted adauga un rezultat pastrand ordinea descrescatoare dupa numarul de cuvinte.
static void insert_word_count_sorted(SharedData *data, const char *path, long count) {
    WordCountEntry *entry = calloc(1, sizeof(*entry));
    if (entry == NULL) {
        perror("calloc");
        return;
    }

    entry->path = duplicate_string(path);
    if (entry->path == NULL) {
        free(entry);
        return;
    }
    entry->word_count = count;

    (void)pthread_mutex_lock(&data->word_count_mutex);

    if (data->word_counts == NULL || count > data->word_counts->word_count) {
        entry->next = data->word_counts;
        data->word_counts = entry;
    } else {
        WordCountEntry *current = data->word_counts;
        while (current->next != NULL && current->next->word_count >= count) {
            current = current->next;
        }
        entry->next = current->next;
        current->next = entry;
    }

    (void)pthread_mutex_unlock(&data->word_count_mutex);
}

// insert_average_sorted adauga un rezultat pastrand ordinea crescatoare dupa media lungimii liniilor.
static void insert_average_sorted(SharedData *data, const char *path, double average) {
    AverageEntry *entry = calloc(1, sizeof(*entry));
    if (entry == NULL) {
        perror("calloc");
        return;
    }

    entry->path = duplicate_string(path);
    if (entry->path == NULL) {
        free(entry);
        return;
    }
    entry->average_line_length = average;

    (void)pthread_mutex_lock(&data->average_mutex);

    if (data->averages == NULL || average < data->averages->average_line_length) {
        entry->next = data->averages;
        data->averages = entry;
    } else {
        AverageEntry *current = data->averages;
        while (current->next != NULL && current->next->average_line_length <= average) {
            current = current->next;
        }
        entry->next = current->next;
        current->next = entry;
    }

    (void)pthread_mutex_unlock(&data->average_mutex);
}

// insert_longest_word adauga la final rezultatul cu cel mai lung cuvant dintr-un fisier.
static void insert_longest_word(SharedData *data, const char *path, const char *word) {
    LongestWordEntry *entry = calloc(1, sizeof(*entry));
    if (entry == NULL) {
        perror("calloc");
        return;
    }

    entry->path = duplicate_string(path);
    entry->word = duplicate_string(word);
    if (entry->path == NULL || entry->word == NULL) {
        free(entry->path);
        free(entry->word);
        free(entry);
        return;
    }
    entry->length = strlen(word);

    (void)pthread_mutex_lock(&data->longest_mutex);

    if (data->longest_words == NULL) {
        data->longest_words = entry;
    } else {
        LongestWordEntry *current = data->longest_words;
        while (current->next != NULL) {
            current = current->next;
        }
        current->next = entry;
        entry->prev = current;
    }

    (void)pthread_mutex_unlock(&data->longest_mutex);
}

// Functii care fac lucrul efectiv pe fisiere.

// traverse_directory parcurge recursiv directoarele si pune fisierele .txt in cozi.
static void traverse_directory(SharedData *data, const char *directory_path) {
    // opendir deschide directorul ca sa poata fi citit cu readdir.
    DIR *directory = opendir(directory_path);
    if (directory == NULL) {
        perror("opendir");
        return;
    }

    struct dirent *entry = NULL;
    // readdir intoarce pe rand intrarile din director.
    while (stop_requested == 0 && (entry = readdir(directory)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        char full_path[PATH_BUFFER_SIZE];
        int needed = snprintf(full_path, sizeof(full_path), "%s/%s", directory_path, entry->d_name); // NOLINT(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
        if (needed < 0 || (size_t)needed >= sizeof(full_path)) {
            (void)safe_fprintf(stderr, "Cale prea lunga, se ignora un fisier/director.\n");
            continue;
        }

        struct stat file_info;
        // lstat obtine informatii despre calea curenta fara sa urmeze link-uri simbolice.
        if (lstat(full_path, &file_info) != 0) {
            perror("lstat");
            continue;
        }

        if (S_ISDIR(file_info.st_mode)) {
            traverse_directory(data, full_path);
        } else if (S_ISREG(file_info.st_mode) && has_txt_extension(full_path)) {
            (void)queue_push(&data->found_for_preprocess, full_path, NULL);
            (void)queue_push(&data->found_for_longest, full_path, NULL);
        }
    }

    // closedir inchide descriptorul de director.
    if (closedir(directory) != 0) {
        perror("closedir");
    }
}

// create_processed_file creeaza un fisier temporar fara linii goale.
static char *create_processed_file(const char *original_path) {
    // fopen cu modul "r" deschide fisierul original pentru citire.
    FILE *input = fopen(original_path, "r");
    if (input == NULL) {
        perror("fopen input");
        return NULL;
    }

    char temp_path[TEMP_NAME_SIZE];
    // snprintf construieste numele fisierului temporar fara sa depaseasca bufferul.
    int needed = snprintf(temp_path, sizeof(temp_path), "/tmp/pcd9_processed_%ld_%d.txt", (long)getpid(), rand()); // NOLINT(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
    if (needed < 0 || (size_t)needed >= sizeof(temp_path)) {
        (void)fclose(input);
        return NULL;
    }

    // fopen cu modul "w" creeaza fisierul temporar pentru scriere.
    FILE *output = fopen(temp_path, "w");
    if (output == NULL) {
        perror("fopen output");
        (void)fclose(input);
        return NULL;
    }

    char line[LINE_BUFFER_SIZE];
    // fgets citeste cate o linie, iar fputs o scrie in fisierul temporar.
    while (stop_requested == 0 && fgets(line, sizeof(line), input) != NULL) {
        if (!line_is_empty_or_spaces(line)) {
            if (fputs(line, output) == EOF) {
                perror("fputs");
                break;
            }
        }
    }

    if (fclose(input) != 0) {
        perror("fclose input");
    }
    if (fclose(output) != 0) {
        perror("fclose output");
    }

    return duplicate_string(temp_path);
}

// count_words_in_file numara cuvintele dintr-un fisier.
static long count_words_in_file(const char *path) {
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        perror("fopen count_words");
        return 0;
    }

    long count = 0;
    int inside_word = 0;
    int character = 0;

    // fgetc citeste cate un caracter pana la EOF.
    while (stop_requested == 0 && (character = fgetc(file)) != EOF) {
        if (isspace(character)) {
            inside_word = 0;
        } else if (inside_word == 0) {
            inside_word = 1;
            count++;
        }
    }

    if (fclose(file) != 0) {
        perror("fclose count_words");
    }

    return count;
}

// average_line_length_in_file calculeaza media lungimii liniilor dintr-un fisier.
static double average_line_length_in_file(const char *path) {
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        perror("fopen average");
        return 0.0;
    }

    char line[LINE_BUFFER_SIZE];
    long total_length = 0;
    long line_count = 0;

    // strlen masoara lungimea liniei dupa eliminarea caracterului newline.
    while (stop_requested == 0 && fgets(line, sizeof(line), file) != NULL) {
        remove_newline(line);
        total_length += (long)strlen(line);
        line_count++;
    }

    if (fclose(file) != 0) {
        perror("fclose average");
    }

    if (line_count == 0) {
        return 0.0;
    }

    return (double)total_length / (double)line_count;
}

// find_longest_word_in_file cauta cel mai lung cuvant alfanumeric din fisier.
static void find_longest_word_in_file(SharedData *data, const char *path) {
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        perror("fopen longest");
        return;
    }

    char current_word[WORD_BUFFER_SIZE];
    char longest_word[WORD_BUFFER_SIZE];
    size_t current_length = 0;
    size_t longest_length = 0;
    int character = 0;

    current_word[0] = '\0';
    longest_word[0] = '\0';

    // isalnum decide daca un caracter face parte dintr-un cuvant.
    while (stop_requested == 0 && (character = fgetc(file)) != EOF) {
        if (isalnum(character)) {
            if (current_length + 1 < sizeof(current_word)) {
                current_word[current_length] = (char)character;
                current_length++;
                current_word[current_length] = '\0';
            }
        } else {
            if (current_length > longest_length) {
                strcpy(longest_word, current_word); // NOLINT(clang-analyzer-security.insecureAPI.strcpy)
                longest_length = current_length;
            }
            current_length = 0;
            current_word[0] = '\0';
        }
    }

    if (current_length > longest_length) {
        strcpy(longest_word, current_word); // NOLINT(clang-analyzer-security.insecureAPI.strcpy)
        longest_length = current_length;
    }

    if (fclose(file) != 0) {
        perror("fclose longest");
    }

    if (longest_length > 0) {
        insert_longest_word(data, path, longest_word);
    }
}

// Functii rulate de thread-uri.

// mark_thread_finished mareste contorul thread-urilor terminate si anunta main.
static void mark_thread_finished(SharedData *data) {
    (void)pthread_mutex_lock(&data->done_mutex);
    data->finished_threads++;
    pthread_cond_signal(&data->done_cond);
    (void)pthread_mutex_unlock(&data->done_mutex);
}

// thread_find_txt_files gaseste fisiere .txt si le trimite catre cele doua etape urmatoare.
static void *thread_find_txt_files(void *arg) {
    SharedData *data = arg;
    // pthread_barrier_wait asteapta pana cand toate thread-urile sunt pregatite.
    (void)pthread_barrier_wait(&start_barrier);

    traverse_directory(data, data->start_directory);

    queue_close(&data->found_for_preprocess);
    queue_close(&data->found_for_longest);
    mark_thread_finished(data);
    return NULL;
}

// thread_preprocess_files elimina liniile goale si distribuie fisierele temporare.
static void *thread_preprocess_files(void *arg) {
    SharedData *data = arg;
    (void)pthread_barrier_wait(&start_barrier);

    while (stop_requested == 0) {
        QueueNode *node = queue_pop(&data->found_for_preprocess);
        if (node == NULL) {
            break;
        }

        char *processed_path = create_processed_file(node->original_path);
        if (processed_path != NULL) {
            (void)queue_push(&data->processed_for_words, node->original_path, processed_path);
            (void)queue_push(&data->processed_for_average, node->original_path, processed_path);
            free(processed_path);
        }

        free_queue_node(node);
    }

    queue_close(&data->processed_for_words);
    queue_close(&data->processed_for_average);
    mark_thread_finished(data);
    return NULL;
}

// thread_count_words numara cuvintele din fisierele preprocesate.
static void *thread_count_words(void *arg) {
    SharedData *data = arg;
    (void)pthread_barrier_wait(&start_barrier);

    while (stop_requested == 0) {
        QueueNode *node = queue_pop(&data->processed_for_words);
        if (node == NULL) {
            break;
        }

        long count = count_words_in_file(node->processed_path);
        insert_word_count_sorted(data, node->original_path, count);
        free_queue_node(node);
    }

    mark_thread_finished(data);
    return NULL;
}

// thread_average_lines calculeaza media lungimii liniilor din fisierele preprocesate.
static void *thread_average_lines(void *arg) {
    SharedData *data = arg;
    (void)pthread_barrier_wait(&start_barrier);

    while (stop_requested == 0) {
        QueueNode *node = queue_pop(&data->processed_for_average);
        if (node == NULL) {
            break;
        }

        double average = average_line_length_in_file(node->processed_path);
        insert_average_sorted(data, node->original_path, average);
        free_queue_node(node);
    }

    mark_thread_finished(data);
    return NULL;
}

// thread_longest_words cauta cel mai lung cuvant in fisierele originale.
static void *thread_longest_words(void *arg) {
    SharedData *data = arg;
    (void)pthread_barrier_wait(&start_barrier);

    while (stop_requested == 0) {
        QueueNode *node = queue_pop(&data->found_for_longest);
        if (node == NULL) {
            break;
        }

        find_longest_word_in_file(data, node->original_path);
        free_queue_node(node);
    }

    mark_thread_finished(data);
    return NULL;
}

// Functii pentru afisare, initializare si eliberare.

// print_results afiseaza cele trei liste de rezultate.
static void print_results(SharedData *data) {
    puts("\n===== Dictionar sortat descrescator dupa numarul de cuvinte =====");
    for (WordCountEntry *current = data->word_counts; current != NULL; current = current->next) {
        printf("%ld cuvinte -> %s\n", current->word_count, current->path);
    }

    puts("\n===== Lista sortata crescator dupa media lungimii liniilor =====");
    for (AverageEntry *current = data->averages; current != NULL; current = current->next) {
        printf("%.2f caractere/linie -> %s\n", current->average_line_length, current->path);
    }

    puts("\n===== Cele mai lungi cuvinte din fiecare fisier =====");
    for (LongestWordEntry *current = data->longest_words; current != NULL; current = current->next) {
        printf("%s -> %s (%zu caractere)\n", current->path, current->word, current->length);
    }
}

// free_results elibereaza memoria folosita de listele de rezultate.
static void free_results(SharedData *data) {
    WordCountEntry *wc = data->word_counts;
    while (wc != NULL) {
        WordCountEntry *next = wc->next;
        free(wc->path);
        free(wc);
        wc = next;
    }

    AverageEntry *avg = data->averages;
    while (avg != NULL) {
        AverageEntry *next = avg->next;
        free(avg->path);
        free(avg);
        avg = next;
    }

    LongestWordEntry *lw = data->longest_words;
    while (lw != NULL) {
        LongestWordEntry *next = lw->next;
        free(lw->path);
        free(lw->word);
        free(lw);
        lw = next;
    }
}

// init_shared_data initializeaza toate cozile, mutex-urile si conditia pentru main.
static int init_shared_data(SharedData *data, const char *directory) {
    // memset pune structura pe zero inainte de initializare.
    memset(data, 0, sizeof(*data)); // NOLINT(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

    int needed = snprintf(data->start_directory, sizeof(data->start_directory), "%s", directory); // NOLINT(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
    if (needed < 0 || (size_t)needed >= sizeof(data->start_directory)) {
        return -1;
    }

    if (queue_init(&data->found_for_preprocess) != 0) {
        return -1;
    }
    if (queue_init(&data->found_for_longest) != 0) {
        return -1;
    }
    if (queue_init(&data->processed_for_words) != 0) {
        return -1;
    }
    if (queue_init(&data->processed_for_average) != 0) {
        return -1;
    }

    if (pthread_mutex_init(&data->word_count_mutex, NULL) != 0) {
        return -1;
    }
    if (pthread_mutex_init(&data->average_mutex, NULL) != 0) {
        return -1;
    }
    if (pthread_mutex_init(&data->longest_mutex, NULL) != 0) {
        return -1;
    }
    if (pthread_mutex_init(&data->done_mutex, NULL) != 0) {
        return -1;
    }
    if (pthread_cond_init(&data->done_cond, NULL) != 0) {
        return -1;
    }

    return 0;
}

// destroy_shared_data distruge mecanismele de sincronizare si elibereaza rezultatele.
static void destroy_shared_data(SharedData *data) {
    queue_destroy(&data->found_for_preprocess);
    queue_destroy(&data->found_for_longest);
    queue_destroy(&data->processed_for_words);
    queue_destroy(&data->processed_for_average);

    (void)pthread_mutex_destroy(&data->word_count_mutex);
    (void)pthread_mutex_destroy(&data->average_mutex);
    (void)pthread_mutex_destroy(&data->longest_mutex);
    (void)pthread_mutex_destroy(&data->done_mutex);
    (void)pthread_cond_destroy(&data->done_cond);

    free_results(data);
}

// close_all_queues inchide toate cozile pentru oprirea thread-urilor.
static void close_all_queues(SharedData *data) {
    queue_close(&data->found_for_preprocess);
    queue_close(&data->found_for_longest);
    queue_close(&data->processed_for_words);
    queue_close(&data->processed_for_average);
}

// main citeste directorul primit ca argument, porneste thread-urile si afiseaza rezultatele.
int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Utilizare: %s <director>\n", argv[0]); // NOLINT(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
        return EXIT_FAILURE;
    }

    // srand initializeaza generatorul folosit de rand pentru nume temporare.
    srand((unsigned int)time(NULL));

    struct sigaction action;
    memset(&action, 0, sizeof(action)); // NOLINT(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
    action.sa_handler = handle_signal;
    sigemptyset(&action.sa_mask);

    if (sigaction(SIGINT, &action, NULL) != 0) {
        perror("sigaction SIGINT");
        return EXIT_FAILURE;
    }
    if (sigaction(SIGTERM, &action, NULL) != 0) {
        perror("sigaction SIGTERM");
        return EXIT_FAILURE;
    }

    SharedData data;
    if (init_shared_data(&data, argv[1]) != 0) {
        (void)safe_fprintf(stderr, "Eroare la initializarea datelor partajate.\n");
        return EXIT_FAILURE;
    }

    if (pthread_barrier_init(&start_barrier, NULL, THREAD_COUNT) != 0) {
        (void)safe_fprintf(stderr, "Eroare la initializarea barierei.\n");
        destroy_shared_data(&data);
        return EXIT_FAILURE;
    }

    pthread_t threads[THREAD_COUNT];
    pthread_attr_t attr;
    // pthread_attr_init pregateste atributele folosite la crearea thread-urilor.
    if (pthread_attr_init(&attr) != 0) {
        (void)safe_fprintf(stderr, "Eroare la pthread_attr_init.\n");
        destroy_shared_data(&data);
        return EXIT_FAILURE;
    }

    // Thread-urile sunt detached, deci main nu foloseste pthread_join.
    if (pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED) != 0) {
        (void)safe_fprintf(stderr, "Eroare la setarea modului detached.\n");
        (void)pthread_attr_destroy(&attr);
        destroy_shared_data(&data);
        return EXIT_FAILURE;
    }

    // functions retine functiile care vor fi rulate de cele 5 thread-uri.
    void *(*functions[THREAD_COUNT])(void *) = {
        thread_find_txt_files,
        thread_preprocess_files,
        thread_count_words,
        thread_average_lines,
        thread_longest_words
    };

    for (int i = 0; i < THREAD_COUNT; i++) {
        // pthread_create porneste fiecare thread cu aceleasi date partajate.
        int result = pthread_create(&threads[i], &attr, functions[i], &data);
        if (result != 0) {
            errno = result;
            perror("pthread_create");
            stop_requested = 1;
            close_all_queues(&data);
            (void)pthread_attr_destroy(&attr);
            destroy_shared_data(&data);
            (void)pthread_barrier_destroy(&start_barrier);
            return EXIT_FAILURE;
        }
    }

    (void)pthread_attr_destroy(&attr);

    // Main asteapta pana cand toate thread-urile termina normal.
    // Daca utilizatorul apasa Ctrl+C, handler-ul seteaza stop_requested = 1.
    while (stop_requested == 0) {
        (void)pthread_mutex_lock(&data.done_mutex);
        if (data.finished_threads == THREAD_COUNT) {
            (void)pthread_mutex_unlock(&data.done_mutex);
            break;
        }
        (void)pthread_mutex_unlock(&data.done_mutex);
        sleep(1);
    }

    if (stop_requested != 0) {
        puts("\nA fost primit SIGINT/SIGTERM. Se trimit semnale SIGTERM catre thread-uri...");
        close_all_queues(&data);
        for (int i = 0; i < THREAD_COUNT; i++) {
            // pthread_kill trimite SIGTERM catre thread-ul indicat.
            (void)pthread_kill(threads[i], SIGTERM);
        }
    }

    (void)pthread_mutex_lock(&data.done_mutex);
    while (data.finished_threads < THREAD_COUNT) {
        // pthread_cond_wait asteapta semnalul ca inca un thread a terminat.
        pthread_cond_wait(&data.done_cond, &data.done_mutex);
    }
    (void)pthread_mutex_unlock(&data.done_mutex);

    print_results(&data);

    (void)pthread_barrier_destroy(&start_barrier);
    destroy_shared_data(&data);
    return EXIT_SUCCESS;
}
/*
make
gcc -std=c17 -Wall -Wextra -Wpedantic -pthread main.c -o tema9

make test
rm -rf .test_tema9 .test_tema9.out
mkdir -p .test_tema9/sub
printf 'unu doi trei\n\npatru\n' > .test_tema9/a.txt
printf 'abcde f\nzz\n' > .test_tema9/sub/b.txt
printf 'nu trebuie citit\n' > .test_tema9/ignorat.md
./tema9 .test_tema9 > .test_tema9.out
grep -F '4 cuvinte -> .test_tema9/a.txt' .test_tema9.out
4 cuvinte -> .test_tema9/a.txt
grep -F '3 cuvinte -> .test_tema9/sub/b.txt' .test_tema9.out
3 cuvinte -> .test_tema9/sub/b.txt
grep -F '8.50 caractere/linie -> .test_tema9/a.txt' .test_tema9.out
8.50 caractere/linie -> .test_tema9/a.txt
grep -F '4.50 caractere/linie -> .test_tema9/sub/b.txt' .test_tema9.out
4.50 caractere/linie -> .test_tema9/sub/b.txt
grep -F '.test_tema9/a.txt -> patru (5 caractere)' .test_tema9.out
.test_tema9/a.txt -> patru (5 caractere)
grep -F '.test_tema9/sub/b.txt -> abcde (5 caractere)' .test_tema9.out
.test_tema9/sub/b.txt -> abcde (5 caractere)

clang-tidy main.c -- -std=c17
Suppressed 9 warnings (9 NOLINT).
*/
