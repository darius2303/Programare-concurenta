/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 1: app2.c
 * Programul genereaza o parola random pe baza optiunilor specificate prin linia de comanda, precum lungimea parolei si includerea numerelor si simbolurilor.
 * Utilizare: ./app2 --length <n> [--numbers] [--symbols]
 * Optiuni:
    * --length/-l <n>: specifica lungimea parolei (obligatoriu)
    * --numbers/-n: include cifre in parola
    * --symbols/-s: include simboluri in parola
    * --help/-h: afiseaza mesajul de utilizare
 *Generarea parolei se face cu ajutorul functiei rand() pentru a selecta caractere aleator dintr-un set de caractere construit in functie de optiunile specificate.
 */
#include <getopt.h> // getopt_long_only
#include <stdio.h> // fprintf, printf
#include <stdlib.h> // atoi, EXIT_SUCCESS, EXIT_FAILURE
#include <string.h> // strncat, strlen
#include <time.h>   // time, srand, rand
// Valori maxime pentru lungimea parolei si dimensiunea setului de caractere
#define MAX_PASSWORD 128
#define CHARSET_SIZE 128
// Functie pentru a afisa utilizarea programului
void print_usage(const char *prog)
{
    printf("Utilizare: %s --length <n> [--numbers] [--symbols]\n",prog);
}

int main(int argc, char *argv[])
{
    // variabile pentru a stoca lungimea parolei, precum si flag-uri pentru includerea numerelor si simbolurilor
    int length = 0;
    int use_numbers = 0;
    int use_symbols = 0;
    // seturi de caractere pentru litere, numere si simboluri
    const char *letters = "abcdefghijklmnopqrstuvwxyz";
    const char *numbers = "0123456789";
    const char *symbols = "!@#$%^&*";
    // charset va contine toate caracterele care vor fi folosite pentru generarea parolei
    char charset[CHARSET_SIZE] = {0};
    // definim optiunile disponibile pentru linia de comanda folosind structura option din getopt.h
    static struct option long_options[] = {
        {"length", required_argument, 0, 'l'},
        {"numbers", no_argument, 0, 'n'},
        {"symbols", no_argument, 0, 's'},
        {"help", no_argument, 0, 'h'},
        {0, 0, 0, 0}};

    int opt;
    // parcurgem argumentele liniei de comanda folosind getopt_long_only pentru a procesa optiunile
    // folosim getopt_long_only pentru a permite optiunilor sa fie specificate cu un singur '-' sau cu '--'
    // "l:nsh" specifica optiunile scurte acceptate, l avand nevoie de un argument, iar n, s, h nu
    while ((opt = getopt_long_only(argc, argv, "l:nsh", long_options, NULL)) != -1)
    {
        // folosim switch pentru a trata fiecare optiune in parte
        switch (opt)
        {
        // daca optiunea este 'l', convertim argumentul la un numar intreg si il stocam in variabila length
        case 'l':
            length = atoi(optarg);
            break;
        // daca optiunea este 'n', setam flag-ul pentru includerea numerelor
        case 'n':
            use_numbers = 1;
            break;
        // daca optiunea este 's', setam flag-ul pentru includerea simbolurilor
        case 's':
            use_symbols = 1;
            break;
        // daca optiunea este 'h', afisam mesajul de utilizare si iesim cu cod de succes
        case 'h':
            print_usage(argv[0]);
            return EXIT_SUCCESS;
        // daca optiunea nu este recunoscuta, afisam mesajul de utilizare si iesim cu cod de eroare
        default:
            print_usage(argv[0]);
            return EXIT_FAILURE;
        }
    }
    // verificam daca lungimea parolei este valida, altfel afisam mesajul de eroare corespunzator si iesim cu cod de eroare
    if (length <= 0 || length > MAX_PASSWORD)
    {
        printf("Lungime invalida\n");
        return EXIT_FAILURE;
    }
    // construim charset-ul care va fi folosit pentru generarea parolei incepand cu literele
    // folosim strncat in loc de strcat pentru a preveni depasirea dimensiunii bufferului charset
    strncat(charset, letters, CHARSET_SIZE - strlen(charset) - 1);

    // daca flag-urile pentru numere si simboluri sunt setate, adaugam aceste seturi de caractere la charset
    if (use_numbers)
    {
        strncat(charset, numbers, CHARSET_SIZE - strlen(charset) - 1);
    }

    if (use_symbols)
    {
        strncat(charset, symbols, CHARSET_SIZE - strlen(charset) - 1);
    }
    // calculam lungimea finala a charset-ului pentru a putea genera parole random folosind acest set de caractere
    int charset_len = strlen(charset);
    // verificam daca charset-ul nu este gol, altfel afisam mesajul de eroare corespunzator si iesim cu cod de eroare
    if (charset_len == 0)
    {
        printf("Charset gol\n");
        return EXIT_FAILURE;
    }
    // initializam generatorul de numere random folosind timpul curent pentru a asigura ca parolele generate sunt diferite la fiecare rulare
    srand((unsigned int)time(NULL));

    printf("Password: ");
    // generam parola random alegand caractere din charset folosind rand() pentru a selecta un index aleator
    for (int i = 0; i < length; i++)
    {
        // calculam un index random in intervalul [0, charset_len - 1] si afisam caracterul corespunzator din charset
        int index = rand() % charset_len;
        printf("%c", charset[index]);
    }

    printf("\n");
    // iesim cu cod de succes dupa ce parola a fost generata si afisata
    return EXIT_SUCCESS;
}
/*
$ clang-tidy app2.c -- -std=c17
1 warning generated.
Suppressed 1 warnings (1 in non-user code).
Use -header-filter=.* to display errors from all non-system headers.
Use -system-headers to display errors from system headers as well.

$ ./app2 --length 10
Password: ofbtyohlya

$ ./app2 -length 10
Password: vuhetmnydp

$ ./app2 -length 10 --numbers -symbols
Password: ht7v$uo#ih

$ ./app2 -l 10 -numbers -s
Password: ^j6t37gg3y

$ ./app2 -l
./app2: option requires an argument -- 'l'
Utilizare: ./app2 --length <n> [--numbers] [--symbols]

$ ./app2 -l 20 -f
./app2: unrecognized option '-f'
Utilizare: ./app2 --length <n> [--numbers] [--symbols]
*/