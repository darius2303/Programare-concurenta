/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 1: app3.c
 * Programul executa operatiuni asupra variabilelor de mediu conform specificatiilor dintr-un fisier de configurare, in functie de profilul selectat.
 * Utilizare: ./app3 --config <config_file> [--profile <profile_name>] [--max-environ-values <n>] [--allowed-operations <n>] [--help]
 * Optiuni:
    * --config/-c <config_file>: specifica fisierul de configurare (obligatoriu)
    * --profile/-p <profile_name>: specifica profilul din configurare care trebuie folosit (optional, default: "staging")
    * --max-environ-values/-m <n>: specifica numarul maxim de variabile de mediu care pot fi manipulate (optional, default: nelimitat)
    * --allowed-operations/-a <n>: specifica numarul maxim de operatiuni care pot fi executate conform configuratiei (optional, default: nelimitat)
    * --help/-h: afiseaza mesajul de ajutor (optional)
 */
#include <argtable3.h> // Librarie conan pentru parsing argumente de pe linia de comanda: arg_file, arg_str, arg_int, arg_lit, arg_end, arg_parse, arg_print_errors, arg_print_syntax, arg_print_glossary, arg_freetable
#include <libconfig.h> // Librarie conan pentru parsing fisiere de configurare: config_t, config_setting_t, config_init, config_read_file, config_lookup, config_setting_get_member, config_setting_length, config_setting_get_elem, config_setting_lookup_string, config_destroy
#include <stdio.h> // fprintf, perror, getenv, setenv, unsetenv
#include <stdlib.h> // EXIT_SUCCESS, EXIT_FAILURE
#include <string.h> // strcmp, snprintf

#define MAX_KEYS 100 // Numarul maxim de chei unice pentru operatiile din config
#define MAX_KEY_LEN 64 // Lungimea maxima a unei chei (numele variabilei de mediu)
#define ARGTABLE_ERROR_COUNT 20 // Numarul maxim de erori pe care argtable le poate raporta
// Functie helper pentru a verifica daca o cheie exista deja in lista
int key_exists_in_list(char keys[][MAX_KEY_LEN], int count, const char *key)
{
    int i;
    // Iteram prin lista de chei si comparam cu cheia curenta
    for (i = 0; i < count; i++)
    {
        if (strcmp(keys[i], key) == 0)
        {
            return 1;
        }
    }

    return 0;
}
// Functie helper pentru a adauga o cheie in lista daca nu exista deja
int add_key_to_list(char keys[][MAX_KEY_LEN], int *count, const char *key)
{
    // Verificam daca am atins limita maxima de chei
    if ((*count) >= MAX_KEYS)
    {
        return 0;
    }
    // Daca cheia nu exista deja, o adaugam in lista
    if (key_exists_in_list(keys, *count, key) == 0)
    {
        // Folosim snprintf pentru a copia cheia in lista
        // Acest lucru asigura ca nu depasim lungimea maxima a cheii
        // Daca snprintf returneaza o valoare negativa, inseamna ca a aparut o eroare si o raportam cu perror
        if (snprintf(keys[*count], MAX_KEY_LEN, "%s", key) < 0)
        {
            perror("eroare snprintf");
            return 0;
        }
        // Daca am adaugat cu succes cheia, incrementam numarul de chei din lista
        (*count)++;
    }

    return 1;
}

int main(int argc, char *argv[])
{
    struct arg_file *config_arg = arg_file1("c", "config", "<file>", "config file"); // Argument obligatoriu pentru fisierul de configurare
    struct arg_str *profile_arg = arg_str0("p", "profile", "<name>", "profile name"); // Argument optional pentru numele profilului
    struct arg_int *max_env_arg = arg_int0("m", "max-environ-values", "<n>", "max env vars"); // Argument optional pentru numarul maxim de variabile de mediu
    struct arg_int *allowed_ops_arg = arg_int0("a", "allowed-operations", "<n>", "max operations"); // Argument optional pentru numarul maxim de operatiuni
    struct arg_lit *help_arg = arg_lit0("h", "help", "show help"); // Argument optional pentru afisarea mesajului de ajutor
    struct arg_end *end_arg = arg_end(ARGTABLE_ERROR_COUNT); // Structura pentru a raporta erorile de parsing
    // Vectorul de argumente pentru argtable
    void *argtable[] = {config_arg, profile_arg, max_env_arg, allowed_ops_arg, help_arg, end_arg};

    int nerrors; // Variabila pentru a stoca numarul de erori de parsing
    const char *config_path; // Calea catre fisierul de configurare
    const char *profile_name = "staging"; // Numele profilului 
    int max_env = 0; // Nr maxim de variabile de mediu 
    int allowed_ops = 0; // Nr maxim de operatii din config

    config_t cfg; // Structura pentru a stoca configuratia incarcata din fisier
    config_setting_t *profiles; // Setarea pentru lista de profile din config
    config_setting_t *profile; // Setarea pentru profilul selectat din config
    config_setting_t *operations; // Setarea pentru lista de operatiuni din profilul selectat

    int operation_count; // Nr de operatii din profilul selectat
    int i;
    // Matrice pt a stoca cheile unice intalnite si counter 
    char seen_keys[MAX_KEYS][MAX_KEY_LEN] = {{0}};
    int seen_key_count = 0;
    // Verifica daca alocarea pentru argumente a fost facuta cu succes
    // Daca argtable a returnat o eroare, afisam un mesaj si iesim cu cod de eroare
    if (arg_nullcheck(argtable) != 0)
    {
        printf("Eroare: memorie insuficienta\n");
        return EXIT_FAILURE;
    }
    // Parseaza argumentele de pe linia de comanda
    nerrors = arg_parse(argc, argv, argtable);
    // Daca utilizatorul a cerut ajutor sau daca au fost erori de parsing afisam mesajul de ajutor
    if ((help_arg->count > 0) || (nerrors > 0))
    {
        // Afiseaza erorile de parsing daca exista
        if (nerrors > 0)
        {
            arg_print_errors(stderr, end_arg, argv[0]);
        }
        // Afiseaza sintaxa de utilizare
        printf("Utilizare: %s ", argv[0]);
        arg_print_syntax(stdout, argtable, "\n");
        arg_print_glossary(stdout, argtable, "  %-25s %s\n");
        // Elibereaza memoria alocata pentru argumente
        arg_freetable(argtable, sizeof(argtable) / sizeof(argtable[0]));
        // Daca au fost erori de parsing, iesim cu cod de eroare, altfel iesim cu succes
        if (nerrors > 0)
        {
            return EXIT_FAILURE;
        }
        else
        {
            return EXIT_SUCCESS;
        }
    }
    // Calea catre fisierul de configurare
    config_path = config_arg->filename[0];
    // Daca a fost oferit un profil il folosim
    if (profile_arg->count > 0)
    {
        profile_name = profile_arg->sval[0];
    }
    // Daca a fost oferit un numar maxim de variabile de mediu il folosim si verificam daca este valid (> 0)
    if (max_env_arg->count > 0)
    {
        max_env = max_env_arg->ival[0];
        if (max_env <= 0)
        {
            printf("Eroare: --max-environ-values trebuie sa fie > 0\n");
            // Elibereaza memoria alocata pentru argumente
            arg_freetable(argtable, sizeof(argtable) / sizeof(argtable[0]));
            return EXIT_FAILURE;
        }
    }
    // Daca a fost oferit un numar maxim de operatii il folosim si verificam daca este valid (> 0)
    if (allowed_ops_arg->count > 0)
    {
        allowed_ops = allowed_ops_arg->ival[0];
        if (allowed_ops <= 0)
        {
            printf("Eroare: --allowed-operations trbuie sa fie > 0\n");
            // Elibereaza memoria alocata pentru argumente
            arg_freetable(argtable, sizeof(argtable) / sizeof(argtable[0]));
            return EXIT_FAILURE;
        }
    }
    // Intializare struct de configurare
    config_init(&cfg);
    // Incarca fisierul de configurare
    if (config_read_file(&cfg, config_path) == CONFIG_FALSE)
    {
        printf("Eroare de configurare: %s linia %d\n", config_error_text(&cfg), config_error_line(&cfg));
        // Elibereaza memoria alocata pentru configurare si argumente
        config_destroy(&cfg);
        arg_freetable(argtable, sizeof(argtable) / sizeof(argtable[0]));
        return EXIT_FAILURE;
    }
    // Acceseaza setarea pentru profile din configurare
    profiles = config_lookup(&cfg, "profiles");
    // Daca nu exista setarea pentru profile, afisam un mesaj de eroare si iesim
    if (profiles == NULL)
    {
        printf("Eroare: nu exista 'profiles'\n");
        // Elibereaza memoria alocata pentru configurare si argumente
        config_destroy(&cfg);
        arg_freetable(argtable, sizeof(argtable) / sizeof(argtable[0]));
        return EXIT_FAILURE;
    }
    // Cauta profilul specificat in setarea pentru profile
    profile = config_setting_get_member(profiles, profile_name);
    // Daca profilul nu a fost gasit, afisam un mesaj de eroare si iesim
    if (profile == NULL)
    {
        printf("Eroare: profilul '%s' nu a fost gasit\n", profile_name);
        // Elibereaza memoria alocata pentru configurare si argumente
        config_destroy(&cfg);
        arg_freetable(argtable, sizeof(argtable) / sizeof(argtable[0]));
        return EXIT_FAILURE;
    }
    // Cauta lista de operatii in profilul gasit
    operations = config_setting_get_member(profile, "operations");
    // Daca nu exista setarea pentru operatii, afisam un mesaj de eroare si iesim
    if (operations == NULL)
    {
        printf("Eroare: nu exita 'operations'\n");
        // Elibereaza memoria alocata pentru configurare si argumente
        config_destroy(&cfg);
        arg_freetable(argtable, sizeof(argtable) / sizeof(argtable[0]));
        return EXIT_FAILURE;
    }
    // Nr total de operatii din profilul selectat
    operation_count = config_setting_length(operations);
    // Daca nr de operatii depaseste limita de operatii permise, afisam un mesaj de eroare si iesim
    if ((allowed_ops > 0) && (operation_count > allowed_ops))
    {
        printf("Eroare: prea multe operatii in configurare\n");
        // Elibereaza memoria alocata pentru configurare si argumente
        config_destroy(&cfg);
        arg_freetable(argtable, sizeof(argtable) / sizeof(argtable[0]));
        return EXIT_FAILURE;
    }
    // Iteram prin lista de operatii si le executam in ordinea in care apar in configurare
    for (i = 0; i < operation_count; i++)
    {
        // Accesam operatia curenta din lista de operatii
        config_setting_t *op = config_setting_get_elem(operations, i);
        // Variabile pentru valorile extrase din configurare
        const char *action = NULL;
        const char *key = NULL;
        const char *value = NULL;
        const char *env_value = NULL;
        // Verifica pentru fiecare operatie daca exista campurile necesare (action si key)
        if (config_setting_lookup_string(op, "action", &action) == 0 ||
            config_setting_lookup_string(op, "key", &key) == 0)
        {
            printf("Eroare: format invalid pentru operatie\n");
            // Elibereaza memoria alocata pentru configurare si argumente
            config_destroy(&cfg);
            arg_freetable(argtable, sizeof(argtable) / sizeof(argtable[0]));
            return EXIT_FAILURE;
        }
        // Verifica daca cheia a fost intalnita deja in operatiile anterioare, daca nu, o adaugam in lista de chei unice
        // Daca adaugarea esueaza afisam un mesaj de eroare si iesim
        if (add_key_to_list(seen_keys, &seen_key_count, key) == 0)
        {
            printf("Eroare: adaugare cheie in lista\n");
            // Elibereaza memoria alocata pentru configurare si argumente
            config_destroy(&cfg);
            arg_freetable(argtable, sizeof(argtable) / sizeof(argtable[0]));
            return EXIT_FAILURE;
        }
        // Verifica daca numarul de cheii depaseste limita maxima
        if ((max_env > 0) && (seen_key_count > max_env))
        {
            printf("Eroare: numarul maxim de variabile de mediu depasit\n");
            // Elibereaza memoria alocata pentru configurare si argumente
            config_destroy(&cfg);
            arg_freetable(argtable, sizeof(argtable) / sizeof(argtable[0]));
            return EXIT_FAILURE;
        }
        // Executa operatia in functie de tipul specificat in campul action
        // Pentru add verifica daca variabila de mediu exista deja, atunci afisam un mesaj de eroare si iesim, altfel o adaugam folosind setenv
        if (strcmp(action, "add") == 0)
        {
            // Verifica daca campul value exista pentru add
            if (config_setting_lookup_string(op, "value", &value) == 0)
            {
                printf("Eroare: add necesita o valoare\n");
                // Elibereaza memoria alocata pentru configurare si argumente
                config_destroy(&cfg);
                arg_freetable(argtable, sizeof(argtable) / sizeof(argtable[0]));
                return EXIT_FAILURE;
            }
            // Verifica daca variabila de mediu exista deja
            env_value = getenv(key);
            if (env_value != NULL)
            {
                printf("Eroare: variabila '%s' exista deja\n", key);
                // Elibereaza memoria alocata pentru configurare si argumente
                config_destroy(&cfg);
                arg_freetable(argtable, sizeof(argtable) / sizeof(argtable[0]));
                return EXIT_FAILURE;
            }
            // Adauga variabila de mediu folosind setenv, daca setenv esueaza afisam eroarea folosind perror
            if (setenv(key, value, 0) != 0)
            {
                perror("eroare setenv");
                // Elibereaza memoria alocata pentru configurare si argumente
                config_destroy(&cfg);
                arg_freetable(argtable, sizeof(argtable) / sizeof(argtable[0]));
                return EXIT_FAILURE;
            }
            printf(stdout, "ADD %s=%s\n", key, value);
        }
        // Pentru put verifica daca campul value exista apoi adauga sau suprascrie variabila de mediu folosind setenv
        else if (strcmp(action, "put") == 0)
        {
            // Verifica daca campul value exista pentru put
            if (config_setting_lookup_string(op, "value", &value) == 0)
            {
                printf("Eroare: put necesita o valoare\n");
                // Elibereaza memoria alocata pentru configurare si argumente
                config_destroy(&cfg);
                arg_freetable(argtable, sizeof(argtable) / sizeof(argtable[0]));
                return EXIT_FAILURE;
            }
            // Adauga sau suprascrie variabila de mediu folosind setenv
            //daca setenv esueaza afisam eroarea folosind perror
            if (setenv(key, value, 1) != 0)
            {
                perror("eroare setenv");
                // Elibereaza memoria alocata pentru configurare si argumente
                config_destroy(&cfg);   
                arg_freetable(argtable, sizeof(argtable) / sizeof(argtable[0]));
                return EXIT_FAILURE;
            }

            printf(stdout, "PUT %s=%s\n", key, value);
        }
        // Pentru delete verifica daca variabila de mediu exista apoi o sterge folosind unsetenv
        else if (strcmp(action, "delete") == 0)
        {
            // Verifica daca variabila de mediu exista
            env_value = getenv(key);
            if (env_value == NULL)
            {
                printf("Eroare: variabila '%s' nu exista\n", key);
                // Elibereaza memoria alocata pentru configurare si argumente
                config_destroy(&cfg);
                arg_freetable(argtable, sizeof(argtable) / sizeof(argtable[0]));
                return EXIT_FAILURE;
            }
            // Sterge variabila de mediu folosind unsetenv
            // daca unsetenv esueaza afisam eroarea folosind perror
            if (unsetenv(key) != 0)
            {
                perror("eroare unsetenv");
                // Elibereaza memoria alocata pentru configurare si argumente
                config_destroy(&cfg);
                arg_freetable(argtable, sizeof(argtable) / sizeof(argtable[0]));
                return EXIT_FAILURE;
            }

            printf(stdout, "DELETE %s\n", key);
        }
        // Pentru print verifica daca variabila de mediu exista apoi afiseaza valoarea acesteia
        else if (strcmp(action, "print") == 0)
        {
            // Verifica daca variabila de mediu exista
            env_value = getenv(key);
            if (env_value == NULL)
            {
                printf("Eroare: variabila '%s' nu exista\n", key);
                // Elibereaza memoria alocata pentru configurare si argumente
                config_destroy(&cfg);
                arg_freetable(argtable, sizeof(argtable) / sizeof(argtable[0]));
                return EXIT_FAILURE;
            }

            printf(stdout, "PRINT %s=%s\n", key, env_value);
        }
        // Daca actiunea specificata in config nu este recunoscuta afisam un mesaj de eroare si iesim
        else
        {
            printf("Eroare: actiune necunoscuta '%s'\n", action);
            // Elibereaza memoria alocata pentru configurare si argumente
            config_destroy(&cfg);
            arg_freetable(argtable, sizeof(argtable) / sizeof(argtable[0]));
            return EXIT_FAILURE;
        }
    }
    // Elibereaza memoria alocata pentru configurare si argumente
    config_destroy(&cfg);
    arg_freetable(argtable, sizeof(argtable) / sizeof(argtable[0]));
    // Iesim cu cod de succes
    return EXIT_SUCCESS;
}
/*
clang-tidy app3.c -p build
13 warnings generated.
Suppressed 13 warnings (9 in non-user code, 4 with check filters).
Use -header-filter=.* to display errors from all non-system headers. Use -system-headers to display errors from system headers as well.
./build.sh

./build/app3 -c vars.cfg
Eroare: variabila 'TEMP_VAR' nu exista

./build/app3 -c vars.cfg -a 4
Eroare: prea multe operatii in configurare

./build/app3 -c vars.cfg -m 1
Eroare: numarul maxim de variabile de mediu depasit

./build/app3 --help
./build/app3: missing option -c|--config=<file>
Utilizare: ./build/app3  [-h] -c <file> [-p <name>] [-m <n>] [-a <n>]
  -c, --config=<file>       config file
  -p, --profile=<name>      profile name
  -m, --max-environ-values=<n> max env vars
  -a, --allowed-operations=<n> max operations
  -h, --help                show help

./build/app3 -c
./build/app3: option "-c" requires an argument
Utilizare: ./build/app3  [-h] -c <file> [-p <name>] [-m <n>] [-a <n>]
  -c, --config=<file>       config file
  -p, --profile=<name>      profile name
  -m, --max-environ-values=<n> max env vars
  -a, --allowed-operations=<n> max operations
  -h, --help                show help

./build/app3 -c vars.cfg -a -m
./build/app3: invalid argument "-m" to option -a|--allowed-operations=<n>
Utilizare: ./build/app3  [-h] -c <file> [-p <name>] [-m <n>] [-a <n>]
  -c, --config=<file>       config file
  -p, --profile=<name>      profile name
  -m, --max-environ-values=<n> max env vars
  -a, --allowed-operations=<n> max operations
  -h, --help                show help
*/