/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 1: app1.c
 * Programul numara liniile, cuvintele si caracterele dintr-un fisier specificat prin linia de comanda, in functie de optiunile alese.
 * Utilizare: ./app1 --file <filename> [--lines | --words | --chars]
 * Optiuni:
    * --file/-f <filename>: specifica fisierul de intrare (obligatoriu)
    * --lines/-l: numara liniile din fisier
    * --words/-w: numara cuvintele din fisier
    * --chars/-c: numara caracterele din fisier
 */

#include <stdio.h> // printf, fprintf, perror
#include <stdlib.h> // EXIT_SUCCESS, EXIT_FAILURE
#include <getopt.h> // getopt_long, struct option
#include <ctype.h> // isspace


void print_usage(const char *prog)
{
    printf("Utilizare: %s --file <filename> [--lines | --words | --chars]\n", prog);
}
// Functie pentru a numara liniile dintr-un fisier
long count_lines(FILE *f)
{
    long lines = 0;
    int c = fgetc(f);
    // parcurgem fisierul caracter cu caracter, incrementand contorul de linii la fiecare '\n'
    while (c != EOF)
    {
        if (c == '\n')
        {
            lines++;
        }
        c = fgetc(f);
    }

    return lines;
}
// Functie pentru a numara caracterele dintr-un fisier
long count_chars(FILE *f)
{
    long chars = 0;
    int c = fgetc(f);
    // parcurgem fisierul caracter cu caracter, incrementand contorul de caractere pentru fiecare caracter citit
    while (c != EOF)
    {
        chars++;
        c = fgetc(f);
    }

    return chars;
}
// Functie pentru a numara cuvintele dintr-un fisier
long count_words(FILE *f)
{
    long words = 0;
    int c = fgetc(f);
    int in_word = 0;
    // parcurgem fisierul caracter cu caracter si numaram grupurile de caractere separate de spatiu ca fiind cuvinte
    while (c != EOF)
    {
        if (isspace(c))
        {
            in_word = 0;
        }
        else if (in_word == 0)
        {
            in_word = 1;
            words++;
        }
        c = fgetc(f);
    }

    return words;
}

int main(int argc, char *argv[])
{
    // variabila pentru a stoca numele fisierului, precum si flag-uri pentru fiecare operatie de numarare
    char *filename = NULL;
    int count_lines_flag = 0;
    int count_words_flag = 0;
    int count_chars_flag = 0;

    // definim optiunile disponibile pentru linia de comanda folosind structura option din getopt.h
    // format pentru fiecare optiune: {nume lung, tip argument, 0, nume scurt}
    static struct option long_options[] = {
        {"file", required_argument, 0, 'f'},
        {"lines", no_argument, 0, 'l'},
        {"words", no_argument, 0, 'w'},
        {"chars", no_argument, 0, 'c'},
        {0, 0, 0, 0}
    };
    // va retine valoarea returnata de getopt_long
    int opt;
    // parcurgem argumentele liniei de comanda folosind getopt_long, setand variabilele corespunzatoare in functie de optiunile specificate
    // "f:lwc" specifica optiunile scurte acceptate, f avand nevoie de un argument, iar l, w, c nu
    while ((opt = getopt_long(argc, argv, "f:lwc", long_options, NULL)) != -1)
    {
        // folosim switch pentru a trata fiecare optiune in parte
        switch (opt)
        {   
            // daca optiunea este 'f', stocam argumentul (numele fisierului) in variabila filename
            case 'f':
                filename = optarg;
                break;
            // daca optiunea este 'l', setam flag-ul pentru numararea liniilor
            case 'l':
                count_lines_flag = 1;
                break;
            // daca optiunea este 'w', setam flag-ul pentru numararea cuvintelor
            case 'w':
                count_words_flag = 1;
                break;
            // daca optiunea este 'c', setam flag-ul pentru numararea caracterelor
            case 'c':
                count_chars_flag = 1;
                break;
            // daca optiunea nu este recunoscuta, afisam mesajul de utilizare si iesim cu cod de eroare
            default:
                print_usage(argv[0]);
                return EXIT_FAILURE;
        }
    }
    // verificam daca a fost specificat un fisier, altfel afisam mesajul de eroare corespunzator si iesim cu cod de eroare
    if (filename == NULL)
    {
        // daca fprintf esueaza, afisam eroarea folosind perror
        if (fprintf(stderr, "Eroare: --file este o optiune obligatorie\n") < 0) {
            perror("eroare fprintf");
        }
        return EXIT_FAILURE;
    }
    // verificam daca a fost specificata cel putin o operatie de numarare, altfel afisam mesajul de eroare corespunzator si iesim cu cod de eroare
    if ((count_lines_flag || count_words_flag || count_chars_flag) == 0)
    {  
        // daca fprintf esueaza, afisam eroarea folosind perror
        if (fprintf(stderr, "Eroare: alege cel putin o operatie (--lines, --words, --chars)\n") < 0) {
            perror("eroare fprintf");
        }
        return EXIT_FAILURE;
    }
    // incercam sa deschidem fisierul specificat pentru citire
    FILE *f = fopen(filename, "r");
    // daca fopen esueaza, afisam eroarea folosind perror si iesim cu cod de eroare
    if (f == NULL)
    {
        perror("Eroare la deschiderea fisierului");
        return EXIT_FAILURE;
    }
    // daca count_lines_flag este setat, apelam functia count_lines pentru a numara liniile din fisier si afisam rezultatul
    if (count_lines_flag)
    {
        // folosim rewind pentru a ne asigura ca citirea incepe de la inceputul fisierului
        rewind(f);
        printf("Lines: %ld\n", count_lines(f));
    }
    // daca count_words_flag este setat, apelam functia count_words pentru a numara cuvintele din fisier si afisam rezultatul
    if (count_words_flag)
    {
        // folosim rewind pentru a ne asigura ca citirea incepe de la inceputul fisierului
        rewind(f);
        printf("Words: %ld\n", count_words(f));
    }
    // daca count_chars_flag este setat, apelam functia count_chars pentru a numara caracterele din fisier si afisam rezultatul
    if (count_chars_flag)
    {
        // folosim rewind pentru a ne asigura ca citirea incepe de la inceputul fisierului
        rewind(f);
        printf("Chars: %ld\n", count_chars(f));
    }
    // inchidem fisierul dupa ce am terminat de citit
    // daca fclose esueaza, afisam eroarea folosind perror si iesim cu cod de eroare
    if (fclose(f) != 0) {
    perror("eroare fclose");
    return EXIT_FAILURE;
    }
    // daca am ajuns pana aici inseamna ca totul a decurs cu succes asa ca iesim cu cod de succes
    return EXIT_SUCCESS;
}
/*
$ clang-tidy app1.c -- -std=c17
1 warning generated.
Suppressed 1 warnings (1 in non-user code).
Use -header-filter=.* to display errors from all non-system headers.
Use -system-headers to display errors from system headers as well.

$ ./app1 --file test.txt --lines
Lines: 4

$ ./app1 --file test.txt --lines --words --chars
Lines: 4
Words: 8
Chars: 39

$ ./app1 -f test.txt -l -w -c
Lines: 4
Words: 8
Chars: 39

$ ./app1 -f -l -w -c
Eroare la deschiderea fisierului: No such file or directory

$ ./app1 -f
./app1: option requires an argument -- 'f'
Utilizare: ./app1 --file <filename> [--lines | --words | --chars]

$ ./app1 -f test.txt -a
./app1: invalid option -- 'a'
Utilizare: ./app1 --file <filename> [--lines | --words | --chars]
*/