/*
 * Nume si prenume: Cristoi Darius Stefan
 * IR3 2026, subgrupa 1
 * Tema 2: app1 & app2
 * Programul va crea o ierarhie de procese in functie de numarul de procese si subprocese specificat de utilizator respectand structura din enunt
*/
#include <errno.h> // Pentru errno
#include <getopt.h> // Pentru getopt_long
#include <stdio.h> // Pentru printf, fprintf, perror
#include <stdlib.h> // Pentru exit, strtol
#include <string.h> // Pentru strlen
#include <sys/wait.h> // Pentru wait, waitpid
#include <unistd.h> // Pentru fork, getpid, getppid

#define CONVERSION_BASE 10 // Baza pentru conversia numerica

// FUnctie pentru a asifa PID si PPID pentru un proces cu un label specific
void print_process(char *label) {
    printf("Process[%s] PID %d PPID %d\n", label, (int)getpid(), (int)getppid());
}
// Functie pentru a asifa PID si PPID pentru un proces cu un index specific
void print_process_index(int index) {
    printf("Process[%d] PID %d PPID %d\n", index, (int)getpid(), (int)getppid());
}
// Functie pentru a asifa PID si PPID pentru un subprocess
void print_subprocess(int parent_index, int sub_index) {
    printf("Process[%d.%d] PID %d PPID %d\n", parent_index, sub_index, (int)getpid(), (int)getppid());
}
// Functie pentru a afisa mesajul de utilizare a programului
void print_usage(char *program_name) {
    // Verificam daca fprintf a esuat si afisam un mesaj de eroare daca este cazul
    if(fprintf(stderr, "Utilizare: %s --processes/-p <numar> [--subprocesses/-s <numar>]\n", program_name) < 0) {
        perror("Eroare la afisarea mesajului de utilizare");
    }
}
// Functie pentru a parsa si valida optiunile de linie de comanda
// folosim aceasta functi in loc de a utiliza atoi() pentru ca pentru valori precum "abc" aceasta va returna 0 
// ceea ce poate fi interpretat ca o valoare valida
// in timp ce strtol() ne permite sa detectam astfel de erori si sa le gestionam corespunzator
int parse_option(char *text, char *option_name) {

    char *endptr = NULL; // Pointer folosit de strtol pentru a indica unde s-a oprit conversia
    int value = 0; // Variabila pentru a stoca valoarea convertita
    // Verificam daca textul este NULL sau gol, daca da afisam un mesaj de eroare
    if (text == NULL || *text == '\0') {
        if(fprintf(stderr, "Eroare: lipseste valoarea pentru optiunea %s.\n", option_name) < 0) {
            perror("Eroare la afisarea mesajului de eroare");
        }
        return -1;
    }

    errno = 0; // Resetam errno inainte de conversie pentru a detecta eventuale erori
    value = strtol(text, &endptr, CONVERSION_BASE); // Convertim textul la int folosind baza 10
    // Verificam daca a avut loc o eroare in timpul conversiei 
    if (errno != 0) {
        perror("Eroare la conversia valorii");
        return -1;
    }
    // Verificam daca endptr nu indica spre sfarsitul stringului, ceea ce ar indica ca textul contine caractere nevalide
    if (*endptr != '\0') {
        if(fprintf(stderr, "Eroare: valoarea \"%s\" pentru optiunea %s nu este un numar intreg valid.\n", text, option_name) < 0) {
            perror("Eroare la afisarea mesajului de eroare");
        }
        return -1;
    }
    // Verificam daca valoarea este pozitiva
    if (value <= 0) {
        if(fprintf(stderr, "Eroare: valoarea pentru optiunea %s trebuie sa fie un numar intreg pozitiv.\n", option_name) < 0) {
            perror("Eroare la afisarea mesajului de eroare");
        }
        return -1;
    }

    return value;
}
// Functie pentru a crea subprocesele pentru un proces dat
void create_subprocess(int process_index, int subprocesses) {
    // Iteram pentru a crea numarul specificat de subprocese
    for (int j = 1; j <= subprocesses; j++) {
        // Cream un nou proces folosind fork
        pid_t pid = fork();
        // Verificam daca fork a esuat
        if (pid < 0) {
            perror("eroare fork");
            exit(EXIT_FAILURE);
        }
        // Verificam daca suntem in procesul copil
        if (pid == 0) {
            // Afisam informatii despre subprocess
            print_subprocess(process_index, j);
            // Continuam pentru a crea urmatorul subprocess daca este cazul
            continue;
        }
        // Daca suntem in procesul parinte, asteptam ca subprocessul sa se termine inainte de a continua cu urmatorul
        if (waitpid(pid, NULL, 0) < 0) {
            perror("eroare waitpid");
            exit(EXIT_FAILURE);
        }
        
        exit(EXIT_SUCCESS);
    }
}

int main(int argc, char *argv[]) {
    // Variabile pentru a stoca numarul de procese si subprocese
    // un flag pentru a verifica daca optiunea -p a fost specificata
    int processes = -1;
    int subprocesses = 0;
    int has_p_option = 0;
    int option = 0;
    // Definim optiunile lungi pentru getopt_long
    const struct option long_options[] = {
        {"processes", required_argument, NULL, 'p'},
        {"subprocesses", required_argument, NULL, 's'},
        {NULL, 0, NULL, 0}
    };
    // Parcurgem optiunile de linie de comanda folosind getopt_long
    while ((option = getopt_long(argc, argv, "p:s:", long_options, NULL)) != -1) {
        // Procesam fiecare optiune in functie de caracterul returnat de getopt_long
        switch (option) {
            // Daca optiunea este -p sau --processes, parsam valoarea si o validam
            case 'p':
                processes = parse_option(optarg, "-p/--processes");
                if (processes < 0) {
                    print_usage(argv[0]);
                    return EXIT_FAILURE;
                }
                has_p_option = 1;
                break;
            // Daca optiunea este -s sau --subprocesses, parsam valoarea si o validam
            case 's':
                subprocesses = parse_option(optarg, "-s/--subprocesses");
                if (subprocesses < 0) {
                    print_usage(argv[0]);
                    return EXIT_FAILURE;
                }
                break;

            // Daca optiunea este necunoscuta, afisam mesajul de utilizare si iesim cu eroare
            default:
                if(fprintf(stderr, "Eroare: optiune necunoscuta.\n") < 0) {
                    perror("Eroare la afisarea mesajului de eroare");
                }
                print_usage(argv[0]);
                return EXIT_FAILURE;
        }
    }
    // Verificam daca optiunea -p a fost specificata, daca nu afisam un mesaj de eroare
    if (has_p_option == 0) {
        if(fprintf(stderr, "Eroare: optiunea -p/--processes este obligatorie.\n") < 0) {
            perror("Eroare la afisarea mesajului de eroare");
        }
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }
    // Verificam daca exista argumente suplimentare dupa optiunile valide, daca da afisam un mesaj de eroare
    if (optind != argc) {
        if(fprintf(stderr, "Eroare: argumente suplimentare invalide.\n") < 0) {
            perror("Eroare la afisarea mesajului de eroare");
        }
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }
    // Afisam informatii despre procesul principal
    print_process("A");
    // Creem procesul B folosind fork
    pid_t pid_b = fork();
    // Verificam daca fork a esuat
    if (pid_b < 0) {
        perror("fork");
        return EXIT_FAILURE;
    }
    // Verificam daca suntem in procesul copil (B)
    if (pid_b == 0) {
        // Afisam informatii despre procesul B
        print_process("B");
        // Creem procesul 0 folosind fork
        pid_t pid_0 = fork();
        // Verificam daca fork a esuat
        if (pid_0 < 0) {
            perror("eroare fork");
            exit(EXIT_FAILURE);
        }
        // Verificam daca suntem in procesul copil (0)
        if (pid_0 == 0) {
            // Afisam informatii despre procesul 0
            print_process("0");
            // Creem procesele specificate de utilizator folosind un loop
            for (int i = 1; i <= processes; i++) {
                // Creem un nou proces folosind fork
                pid_t child_pid = fork();
                // Verificam daca fork a esuat
                if (child_pid < 0) {
                    perror("eroare fork");
                    exit(EXIT_FAILURE);
                }
                // Verificam daca suntem in procesul copil, daca da afisam informatiile despre proces si cream subprocesele daca este cazul
                if (child_pid == 0) {
                    print_process_index(i);

                    if (subprocesses > 0) {
                        create_subprocess(i, subprocesses);
                    }
                
                    exit(EXIT_SUCCESS);
                }
            }
            // Asteptam ca toate procesele copil sa se termine
            for (int i = 0; i < processes; i++) {
                if (wait(NULL) < 0) {
                    perror("eroare wait");
                    exit(EXIT_FAILURE);
                }
            }

            exit(EXIT_SUCCESS);
        }
        // Asteptam ca procesul 0 sa se termine inainte de a continua
        if (waitpid(pid_0, NULL, 0) < 0) {
            perror("eroare waitpid");
            exit(EXIT_FAILURE);
        }

        exit(EXIT_SUCCESS);
    }
    // Asteptam ca procesul B sa se termine inainte de a continua
    if (waitpid(pid_b, NULL, 0) < 0) {
        perror("eroare waitpid");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
/*
gcc app1.c -o app1
clang-tidy app1.c -- -std=c17
1 warning generated.
Suppressed 1 warnings (1 in non-user code).
Use -header-filter=.* to display errors from all non-system headers.
Use -system-headers to display errors from system headers as well.

./app1 -p 3
Process[A] PID 20813 PPID 20755
Process[B] PID 20814 PPID 20813
Process[0] PID 20815 PPID 20814
Process[1] PID 20816 PPID 20815
Process[2] PID 20817 PPID 20815
Process[3] PID 20818 PPID 20815

./app1 -p 3 -s 4
Process[A] PID 20837 PPID 20755
Process[B] PID 20838 PPID 20837
Process[0] PID 20839 PPID 20838
Process[1] PID 20840 PPID 20839
Process[2] PID 20841 PPID 20839
Process[3] PID 20843 PPID 20839
Process[1.1] PID 20842 PPID 20840
Process[2.1] PID 20844 PPID 20841
Process[1.2] PID 20846 PPID 20842
Process[3.1] PID 20845 PPID 20843
Process[2.2] PID 20847 PPID 20844
Process[1.3] PID 20848 PPID 20846
Process[3.2] PID 20849 PPID 20845
Process[2.3] PID 20850 PPID 20847
Process[1.4] PID 20851 PPID 20848
Process[3.3] PID 20852 PPID 20849
Process[2.4] PID 20853 PPID 20850
Process[3.4] PID 20854 PPID 20852

./app1 -s 3
Eroare: optiunea -p/--processes este obligatorie.
Utilizare: ./app1 --processes/-p <numar> [--subprocesses/-s <numar>]

./app1 -p -2
Eroare: valoarea pentru optiunea -p/--processes trebuie sa fie un numar intreg pozitiv.
Utilizare: ./app1 --processes/-p <numar> [--subprocesses/-s <numar>]

./app1 -p ads
Eroare: valoarea "ads" pentru optiunea -p/--processes nu este un numar intreg valid.
Utilizare: ./app1 --processes/-p <numar> [--subprocesses/-s <numar>]
*/