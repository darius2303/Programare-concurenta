# Tema 10 PCD - Nivel C

Tema este impartita in doua probleme.

## Compilare

```bash
make
```

## Problema 1

Program principal:

```bash
./p1_multiplexer -p output.txt -i input.txt
```

Surse folosite:

1. socket INET TCP pe portul 9090
2. socket UNIX la `/tmp/tema10_unix_socket`
3. pipe anonim creat intern cu `pipe()` si `fork()`
4. FIFO la `/tmp/tema10_fifo`
5. fisier text primit cu `-i`

Testare din alte terminale:

```bash
./p1_inet_sender "mesaj de test din INET"
./p1_unix_sender "mesaj de test din UNIX"
./p1_fifo_writer "mesaj de test din FIFO"
cat output.txt
```

Oprire program principal: `Ctrl+C`.

## Problema 2

Server TCP:

```bash
./p2_server 8080
```

Client:

```bash
./p2_client 127.0.0.1 8080
```

Comenzi acceptate de server:

```text
UPPER salut
LOWER SALUT
REVERSE abcdef
COUNT ana are mere
STATS ana are 2 mere
QUIT
```

Serverul creeaza cate un thread detached pentru fiecare client conectat.
