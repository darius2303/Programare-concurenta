/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 3: system.c
 * Programul creaza un shell simplu care primeste comenzi de la utilizator si le executa folosind fork si execl
 */
#include "libconfig.h" // config_t, config_init, config_read_file, config_lookup_string, config_destroy, CONFIG_FALSE
#include <ctype.h> // isspace
#include <errno.h> // errno
#include <stdio.h> // fprintf, perror, printf, fgets
#include <stdlib.h> // exit, EXIT_FAILURE, EXIT_SUCCESS
#include <string.h> // strlen, strchr, strcmp, strncpy, strtok, memmove
#include <sys/types.h> // pid_t
#include <sys/wait.h> // waitpid, WEXITSTATUS, WIFEXITED, WIFSIGNALED, WTERMSIG, WIFSTOPPED, WSTOPSIG
#include <unistd.h> // fork, execve

#define CONFIG_PATH "shell_config.cfg" // calea catre fisierul de configurare
#define CREDENTIALS_PATH "credentials.txt" // calea catre fisierul cu username si parola
#define MAX_INPUT 1024 // dimensiunea maxima a unei comenzi sau a unui username/parola
#define MAX_PROMPT 128 // dimensiunea maxima a promptului
#define MAX_LINE 256 // dimensiunea maxima a unei linii din fisierul de credentiale
#define MAX_COMMANDS 100 // numarul maxim de comenzi care pot fi executate in adapted_system
// strcutura pentru a stoca configuratia shell-ului
// in acest caz doar promptul care va fi afisat la fiecare comanda introdusa de utilizator
struct ShellConfig {
    char prompt[MAX_PROMPT];
};

// structura pentru a stoca informatii despre procesele copil create in adapted_system
// include pid-ul procesului copil si comanda care trebuie executata de acesta
struct ChildInfo {
    pid_t pid;
    char command[MAX_INPUT];
};
// functie pentru a elimina newline-ul de la sfarsitul unui string
void remove_newline(char *s) {
    // daca stringul este NULL nu facem nimic
    if (s == NULL) {
        return;
    }
    // inlocuim newline-ul de la sfarsitul stringului cu null
    size_t len = strlen(s);
    if (len > 0 && s[len - 1] == '\n') {
        s[len - 1] = '\0';
    }
}
// functie pentru a elimina spatiile de la inceputul si sfarsitul unui string
void remove_spaces(char *s) {
    // daca stringul este NULL nu facem nimic
    if (s == NULL) {
        return;
    }
    // eliminam spatiile de la inceputul stringului
    size_t start = 0;
    // folosim isspace pentru a verifica daca caracterul este un spatiu
    // iteram pana gasim primul caracter care nu este un spatiu 
    while (isspace((unsigned char)s[start])) {
        start++;
    }
    // daca am gasit un caracter care nu este un spatiu, mutam stringul in fata astfel incat sa eliminam spatiile de la inceput
    if (start > 0) {
        memmove(s, s + start, strlen(s + start) + 1);
    }
    // eliminam spatiile de la sfarsitul stringului
    size_t len = strlen(s);
    // iteram de la sfarsitul stringului spre inceput pana gasim primul caracter care nu este un spatiu
    // cat timp gasim spatii, inlocuim ultimul caracter cu null si scadem lungimea stringului
    while (len > 0 && isspace((unsigned char)s[len - 1])) {
        s[len - 1] = '\0';
        len--;
    }
}
// functie pentru a incarca configuratia shell-ului din fisierul de configurare folosind libconfig
// ia ca parametru un pointer catre structura ShellConfig in care va stoca configuratia incarcata
int load_config(struct ShellConfig *cfg) {
    // daca cfg este NULL afisam un mesaj de eroare si returnam 0 pentru a indica o eroare
    if (cfg == NULL) {
        if(fprintf(stderr, "eroare load_config: cfg este NULL\n") < 0) {
            perror("eroare fprintf");
        }
        return 0;
    }
    
    config_t config; // structura pentru a stoca configuratia incarcata din fisier
    // initializam structura de configuratie folosind config_init pentru a putea folosi celelalte functii din libconfig
    config_init(&config);
    // setam un prompt default in cazul in care fisierul de configurare nu poate fi citit sau nu contine campul "prompt"
    strncpy(cfg->prompt, "PCD-Shell> ", sizeof(cfg->prompt) - 1);
    // setam ultimul caracter al promptului la null pentru a ne asigura ca stringul este corect terminat
    cfg->prompt[sizeof(cfg->prompt) - 1] = '\0';
    // incercam sa citim fisierul de configurare folosind config_read_file
    // daca citirea fisierului de configurare esueaza, afisam un mesaj de eroare care include numele fisierului, linia si textul erorii 
    // ne folosind de functiile config_error_file, config_error_line si config_error_text
    if (config_read_file(&config, CONFIG_PATH) == CONFIG_FALSE) {
        // daca fprintf returneaza o eroare, afisam un mesaj de eroare
        if(fprintf(stderr, "Eroare de configurare in fisierul %s la linia %d: %s\n", config_error_file(&config), config_error_line(&config), config_error_text(&config)) < 0) {
            perror("eroare fprintf");
        }
        if(fprintf(stderr, "Se foloseste promptul default.\n") < 0) {
            perror("eroare fprintf");
        }
        config_destroy(&config); // eliberam resursele alocate pentru structura de configuratie folosind config_destroy
        return 1;
    }

    const char *prompt = NULL; // pointer pentru a stoca valoarea campului "prompt" din fisierul de configurare
    // incercam sa obtinem valoarea campului "prompt" din fisierul de configurare folosind config_lookup_string
    // daca nu am gasit campul "prompt" in fisierul de configurare, afisam un mesaj de eroare
    if (!config_lookup_string(&config, "prompt", &prompt)) {
        if(fprintf(stderr, "Campul \"prompt\" lipseste in %s\n", CONFIG_PATH) < 0) {
            perror("eroare fprintf");
        }
        config_destroy(&config); // eliberam resursele alocate pentru structura de configuratie folosind config_destroy
        return 0;
    }
    // copiem valoarea campului "prompt" in structura ShellConfig folosind strncpy pentru a evita depasirea dimensiunii promptului si pentru a evita erorile clang-tidy
    strncpy(cfg->prompt, prompt, sizeof(cfg->prompt) - 1);
    cfg->prompt[sizeof(cfg->prompt) - 1] = '\0'; // setam ultimul caracter al promptului la null 

    config_destroy(&config); // eliberam resursele alocate pentru structura de configuratie folosind config_destroy
    return 1; // returnam 1 pentru a indica ca incarcarea configuratiei a fost realizata cu succes
}
// functie pentru a verifica daca username-ul si parola sunt corecte
void login(char * const username, char * const password) {
    // verificam daca username-ul sau parola sunt NULL
    // daca da, afisam un mesaj de eroare si iesim din program
    if (username == NULL || password == NULL) {
        if(fprintf(stderr, "eroare login: username-ul sau parola sunt NULL\n") < 0) {
            perror("eroare fprintf");
        }
        exit(EXIT_FAILURE);
    }
    // deschidem fisierul cu informatiile de autentificare in modul citire
    FILE *file = fopen(CREDENTIALS_PATH, "r");
    // daca fisierul nu a putut fi deschis afisam un mesaj de eroare si iesim din program
    if (file == NULL) {
        perror("fopen");
        exit(EXIT_FAILURE);
    }

    char line[MAX_LINE]; // buffer pentru a citi fiecare linie din fisier cu lungimea maxima MAX_LINE
    // citim fiecare linie din fisier pana la sfarsit cu fgets
    while (fgets(line, sizeof(line), file) != NULL) {
        // eliminam newline-ul de la sfarsitul stringului citit pentru a putea compara corect username-ul si parola
        remove_newline(line);

        char *sep = strchr(line, ':'); // pointer care cauta caracterul ':' in linia citita pentru a separa username-ul de parola
        // daca nu am gasit caracterul ':' in linia citita, inseamna ca formatul liniei este invalid, deci trecem la urmatoarea linie
        if (sep == NULL) {
            continue;
        }

        *sep = '\0'; // inlocuim caracterul ':' cu null pentru a putea separa username-ul de parola
        // pointerul file_username va pointa la inceputul liniei citite si va citi pana la caracterul null, adica va citi username-ul
        char *file_username = line;
        // pointerul file_password va pointa la caracterul de dupa null si va citi pana la caracterul null de la finalul liniei, adica va citi parola
        char *file_password = sep + 1;
        // comparam username-ul si parola citite din fisier cu cele introduse de utilizator folosind strcmp
        // daca ambele sunt corecte, afisam un mesaj de bun venit, inchidem fisierul si iesim din functie
        if (strcmp(username, file_username) == 0 && strcmp(password, file_password) == 0) {
            // daca fclose returneaza o eroare, afisam un mesaj de eroare si iesim din program
            if(fclose(file) != 0) {
                perror("eroare fclose");
                exit(EXIT_FAILURE);
            }
            printf("Login reusit, bine ai venit!\n");
            return;
        }
    }
    // daca am ajuns aici inseamna ca nu am gasit un username si parola care sa se potriveasca cu cele introduse de utilizator
    // deci afisam un mesaj de login esuat, inchidem fisierul si iesim din program
    // daca fclose returneaza o eroare, afisam un mesaj de eroare si iesim din program
    if(fclose(file) != 0) {
        perror("eroare fclose");   
        exit(EXIT_FAILURE);
    }
    // daca fprintf returneaza o eroare, afisam un mesaj de eroare
    if(fprintf(stderr, "Login esuat! Credentiale invalide!\n") < 0) {
        perror("eroare fprintf");
    }
    exit(EXIT_FAILURE);
}
// functie ce are ca scop sa execute o comanda data ca argument folosind fork si execve
// si sa astepte terminarea procesului copil pentru a returna statusul de iesire al acestuia
int my_system(char * const command) {
    // daca comanda este NULL afisam un mesaj de eroare si returnam -1 pentru a indica o eroare
    if (command == NULL) {
        // daca fprintf returneaza o eroare, afisam un mesaj de eroare
        if(fprintf(stderr, "eroare system: comanda este NULL\n") < 0) {
            perror("eroare fprintf");
        }
        return -1;
    }
    // daca comanda este un string gol afisam un mesaj de eroare si returnam -1 pentru a indica o eroare
    if (strlen(command) == 0) {
        // daca fprintf returneaza o eroare, afisam un mesaj de eroare
        if(fprintf(stderr, "eroare system: comanda goala\n") < 0) {
            perror("eroare fprintf");
        }
        return -1;
    }
    // folosim fork pentru a crea un proces copil care va executa comanda data ca argument
    pid_t pid = fork();
    // daca fork returneaza o valoare negativa inseamna ca a aparut o eroare la crearea procesului copil
    // afisam un mesaj de eroare si returnam -1 pentru a indica o eroare
    if (pid < 0) {
        if(fprintf(stderr, "eroare system: nu s-a putut crea procesul copil\n") < 0) {
            perror("eroare fprintf");
        }
        perror("eroare fork");
        return -1;
    }
    // verificam daca suntem in procesul copil
    if (pid == 0) {
        // folosim execl pentru a executa comanda data ca argument folosind shell-ul /bin/sh cu optiunea -c care permite executarea unei comenzi date ca string
        execl("/bin/sh", "sh", "-c", command, (char *)NULL);
        // daca ajungem aici inseamna ca a aparut o eroare la execl si comanda nu a putut fi executata
        // afisam un mesaj de eroare si iesim din procesul copil cu codul de iesire EXIT_FAILURE pentru a indica o eroare
        perror("eroare execl");
        exit(EXIT_FAILURE);
    }
    // daca suntem aici inseamna ca suntem in procesul parinte 
    // am creat cu succes un proces copil care executa comanda data ca argument
    int status = 0; // variabila in care vom stoca statusul de iesire al procesului copil
    // folosim waitpid pentru a astepta terminarea procesului copil si pentru a obtine statusul de iesire al acestuia
    // daca waitpid returneaza o valoare negativa inseamna ca a aparut o eroare la asteptarea procesului copil
    // afisam un mesaj de eroare si returnam -1 pentru a indica o eroare
    if (waitpid(pid, &status, 0) < 0) {
        perror("eroare waitpid");
        return -1;
    }

    return status; // returnam statusul de iesire al procesului copil pentru a putea fi verificat cand apelam functia my_system in shell()
}
// functie care primeste un string cu mai multe comenzi separate prin ';' si executa fiecare comanda in parte folosind fork si execl
void adapted_system(char * const commands) {
    // daca commands este NULL afisam un mesaj de eroare si iesim din functie
    if (commands == NULL) {
        if(fprintf(stderr, "eroare adapted_system: lista de comenzi este NULL\n") < 0) {
            perror("eroare fprintf");
        }
        return;
    }

    char buffer[MAX_INPUT]; // buffer pentru a stoca o copie a stringului de comenzi pentru a putea folosi strtok fara a modifica stringul original
    strncpy(buffer, commands, sizeof(buffer) - 1); // copiem stringul de comenzi in buffer folosind strncpy pentru a evita depasirea dimensiunii bufferului
    buffer[sizeof(buffer) - 1] = '\0'; // ne asiguram ca ultimul caracter al bufferului este null pentru a evita probleme la parcugerea stringului cu strtok
    // cream un array de structuri ChildInfo pentru a stoca informatii despre procesele copil create pentru fiecare comanda executata in adapted_system
    // acesta va stoca pid-ul procesului copil si comanda care trebuie executata de acesta pentru fiecare proces copil creat
    struct ChildInfo children[MAX_COMMANDS];
    int count = 0; // counter pentru nr de procese copil

    // folosim strtok pentru a sparge stringul de comenzi in comenzi individuale folosind ';' ca separator
    char *info = strtok(buffer, ";"); 
    // cat timp pointerul info nu este NULL, adica cat timp mai avem comenzi de executat, continuam sa parcurgem stringul de comenzi
    while (info != NULL) {
        // eliminam spatiile de la inceputul si sfarsitul comenzii folosind functia remove_spaces pentru a ne asigura ca comanda este corect formata inainte de a o executa
        remove_spaces(info);
        // daca comanda nu este un string gol, o executam intr-un proces copil 
        if (strlen(info) > 0) {
            // daca am depasit numarul maxim de comenzi care pot fi executate in adapted_system afisam un mesaj de eroare si iesim 
            if (count >= MAX_COMMANDS) {
                // daca fprintf returneaza o eroare, afisam un mesaj de eroare
                if(fprintf(stderr, "Prea multe comenzi; maximum este %d\n", MAX_COMMANDS) < 0) {
                    perror("eroare fprintf");
                }
                break;
            }
            // copiem in campul din structura ChildInfo corespondenta procesului copil actual comanda care trebuie executata de acesta
            strncpy(children[count].command, info, sizeof(children[count].command) - 1);
            children[count].command[sizeof(children[count].command) - 1] = '\0'; // setam ultimul caracter al comenzii la null 
            // cream un proces copil folosind fork 
            pid_t pid = fork();
            // verificam daca fork esueaza, daca da afisam o eroare
            if (pid < 0) {
                perror("eroare fork");
            } // verificam daca suntem in procesul copil
            else if (pid == 0) { 
                // folosim execl pentru a executa comanda data ca argument folosind shell-ul /bin/sh cu optiunea -c care permite executarea unei comenzi date ca string
                execl("/bin/sh", "sh", "-c", info, (char *)NULL);
                // daca ajungem aici inseamna ca a aparut o eroare la execl si comanda nu a putut fi executata
                // afisam un mesaj de eroare si iesim din procesul copil cu codul de iesire EXIT_FAILURE pentru a indica o eroare
                perror("eroare execl");
                exit(EXIT_FAILURE);
            } // daca suntem aici inseamna ca suntem in procesul parinte si am creat cu succes un proces copil care executa comanda data ca argument
            else { 
                children[count].pid = pid; // salvam pid-ul procesului copil in structura ChildInfo corespondenta acestuia
                count++; // cresteam counterul de procese copil
            }
        }
        else{
            // daca comanda este un string gol afisam un mesaj de eroare si trecem la urmatoarea comanda
            if(fprintf(stderr, "Eroare: comanda goala ignorata\n") < 0) {
                perror("eroare fprintf");
            }
        }

        info = strtok(NULL, ";"); // continuam sa parcurgem stringul de comenzi cu strtok 
    }
    // dupa ce am creat procesele copil pentru fiecare comanda asteptam terminarea acestora folosind waitpid
    // afisam statusul de iesire al fiecarui proces copil impreuna cu comanda care a fost executata de acesta
    for (int i = 0; i < count; i++) {
        int status = 0; // variabila in care vom stoca statusul de iesire al procesului copil curent
        // folosim waitpid pentru a astepta terminarea procesului copil curent si pentru a obtine statusul de iesire al acestuia
        // daca waitpid returneaza o valoare negativa inseamna ca a aparut o eroare la asteptarea procesului copil si afisam o eroare
        if (waitpid(children[i].pid, &status, 0) < 0) {
            perror("waitpid");
            continue;
        }
        // afisam comanda care a fost executata de procesul copil curent si pid-ul acestuia
        printf("\nComanda: %s\n", children[i].command);
        printf("PID: %d\n", children[i].pid);
        // verificam cum s-a terminat procesul copil curent folosind macro-urile WIFEXITED, WIFSIGNALED si WIFSTOPPED 
        if (WIFEXITED(status)) {
            printf("Exit status = %d\n", WEXITSTATUS(status));
        } else if (WIFSIGNALED(status)) {
            printf("Proces semnalat %d\n", WTERMSIG(status));
        } else if (WIFSTOPPED(status)) {
            printf("Proces oprit %d\n", WSTOPSIG(status));
        } else {
            printf("Stare finala necunoscuta\n");
        }
    }
}
// functie care implementeaza un shell simplu care incarca configuratia din fisierul de configurare
// cere utilizatorului sa se autentifice cu username si parola si apoi permite utilizatorului sa introduca comenzi care sunt executate folosind functia my_system
void shell() {
    struct ShellConfig cfg; // structura pentru a stoca configuratia shell-ului incarcata din fisierul de configurare
    // incercam sa incarcam configuratia shell-ului din fisierul de configurare folosind functia load_config
    if (load_config(&cfg) == 0) {
        perror("Eroare la incarcarea configului");
        exit(EXIT_FAILURE);
    }

    char username[MAX_LINE]; // variabila pentru usernname-ul introdus de utilizator 
    char password[MAX_LINE]; // variabila pentru parola introdusa de utilizator
    char input[MAX_INPUT]; // variabila pentru comanda introdusa de utilizator in shell

    printf("username: "); // afisam mesajul pentru a cere utilizatorului sa introduca username-ul
    // folosim fgets pentru a citi username-ul introdus de utilizator
    // daca fgets returneaza NULL inseamna ca a aparut o eroare la citirea username-ului, afisam un mesaj de eroare
    if (fgets(username, sizeof(username), stdin) == NULL) {
        // daca fprintf returneaza o eroare, afisam un mesaj de eroare
        if(fprintf(stderr, "Eroare la citirea username-ului\n") < 0) {
            perror("eroare fprintf");
        }
        return;
    }
    remove_newline(username); // eliminam newline-ul de la sfarsitul username-ului introdus de utilizator

    printf("password: "); // afisam mesajul pentru a cere utilizatorului sa introduca parola
    // folosim fgets pentru a citi parola introdusa de utilizator
    // daca fgets returneaza NULL inseamna ca a aparut o eroare la citirea parolei, afisam un mesaj de eroare  
    if (fgets(password, sizeof(password), stdin) == NULL) {
        // daca fprintf returneaza o eroare, afisam un mesaj de eroare
        if(fprintf(stderr, "Eroare la citirea parolei\n") < 0) {
            perror("eroare fprintf");
        }
        return;
    }
    remove_newline(password); // eliminam newline-ul de la sfarsitul parolei introdusa de utilizator

    // apelam functia login pentru a verifica daca username-ul si parola introduse de utilizator sunt corecte
    login(username, password); 
    // daca am ajuns aici inseamna ca login-ul a fost realizat cu succes si putem incepe sa acceptam comenzi de la utilizator
    // folosim un loop infinit pentru a accepta comenzi de la utilizator pana cand acesta apasa Ctrl+C pentru a iesi din shell
    while (1) {
        // afisam promptul din fisierul de configurare
        printf("%s", cfg.prompt);
        // folosim fgets pentru a citi comanda introdusa de utilizator
        // daca fgets returneaza NULL inseamna ca utilizatorul a apasat Ctrl+C pentru a iesi din shell sau a aparut o eroare la citirea comenzii
        // inchidem shell-ul si iesim din functie
        if (fgets(input, sizeof(input), stdin) == NULL) {
            printf("\nSe inchide shell-ul...\n");
            break;
        }

        remove_newline(input); // eliminam newline-ul de la sfarsitul comenzii introduse de utilizator
        remove_spaces(input); // eliminam spatiile libere de la inceputul si sfarsitul comenzii
        // daca comanda este un string gol, adica utilizatorul a apasat Enter fara sa introduca o comanda, continuam sa asteptam o comanda valida
        if (strlen(input) == 0) {
            continue;
        }
        // daca comanda introdusa de utilizator este "exit", inchidem shell-ul si iesim din functie
        if (strcmp(input, "exit") == 0) {
            break;
        }
        // apelam functia my_system pentru a executa comanda introdusa de utilizator si pentru a obtine statusul de iesire al procesului copil care executa comanda
        int status = my_system(input);
        // daca statusul returnat de my_system este -1 inseamna ca a aparut o eroare la executarea comenzii
        // afisam un mesaj de eroare si continuam sa asteptam o comanda valida
        if (status == -1) {
            if(fprintf(stderr, "Executia comenzii a esuat\n") < 0) {
                perror("eroare fprintf");
            }
            continue;
        }
        // daca statusul returnat de my_system este diferit de -1, adica comanda a fost executata cu succes, afisam statusul de iesire al procesului copil care executa comanda
        // folosim macro-urile WIFEXITED si WIFSIGNALED 
        if (WIFEXITED(status)) {
            printf("Exit status: %d\n", WEXITSTATUS(status));
        } else if (WIFSIGNALED(status)) {
            printf("Proces semnalat: %d\n", WTERMSIG(status));
        }
    }
}

int main() {
    shell(); // apleam shell-ul pentru a incepe sa acceptam comenzi de la utilizator

    char commands[] = "echo test; pwd; ls -l"; // lista de comenzi pentru a testa adapted_system
    adapted_system(commands);
    return EXIT_SUCCESS;
}
/*
clang-tidy system.c -- -std=c17
1 warning generated.
Suppressed 1 warnings (1 in non-user code).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well.

cat credentials.txt
darius:1234
admin:admin
student:parola 

./system
username: darius
password: 3432423
Login esuat! Credentiale invalide!

./system
username: darius
password: 1234
Login reusit, bine ai venit!
PCD-Shell> echo hello
hello
Exit status: 0
PCD-Shell> ls
credentials.txt  execl.c  execle.c  execlp.c  execv.c  execve.c  execvp.c          system
execl            execle   execlp    execv     execve   execvp    shell_config.cfg  system.c
Exit status: 0
PCD-Shell> ls;pwd;ls -l
credentials.txt  execl.c  execle.c  execlp.c  execv.c  execve.c  execvp.c          system
execl            execle   execlp    execv     execve   execvp    shell_config.cfg  system.c
/mnt/c/users/trombalau/pcd/tema3
total 168
-rwxrwxrwx 1 darius darius    38 Mar 22 20:16 credentials.txt
-rwxrwxrwx 1 darius darius 16224 Mar 22 18:55 execl
-rwxrwxrwx 1 darius darius  1883 Mar 22 18:56 execl.c
-rwxrwxrwx 1 darius darius 16224 Mar 22 18:56 execle
-rwxrwxrwx 1 darius darius  2186 Mar 22 18:57 execle.c
-rwxrwxrwx 1 darius darius 16224 Mar 22 18:57 execlp
-rwxrwxrwx 1 darius darius  1969 Mar 22 18:57 execlp.c
-rwxrwxrwx 1 darius darius 16224 Mar 22 18:51 execv
-rwxrwxrwx 1 darius darius  2538 Mar 22 18:53 execv.c
-rwxrwxrwx 1 darius darius 16224 Mar 22 18:54 execve
-rwxrwxrwx 1 darius darius  2151 Mar 22 18:54 execve.c
-rwxrwxrwx 1 darius darius 16224 Mar 22 18:55 execvp
-rwxrwxrwx 1 darius darius  2156 Mar 22 18:55 execvp.c
-rwxrwxrwx 1 darius darius    23 Mar 22 20:14 shell_config.cfg
-rwxrwxrwx 1 darius darius 21312 Mar 22 22:02 system
-rwxrwxrwx 1 darius darius 22861 Mar 22 22:02 system.c
Exit status: 0
PCD-Shell> lsss
sh: 1: lsss: not found
Exit status: 127
PCD-Shell> ^C
*/