/*
 * Práctica 1 - Ejercicio 3
 * Árbol de procesos y memoria compartida.
 *
 * Uso: ./hijos <x> <y>
 *
 * Se crea una cadena vertical de x procesos (además del superpadre) y el
 * último proceso de la cadena crea y hojas. Los PID de la cadena y de las
 * hojas se guardan en un segmento de memoria compartida para que el
 * superpadre pueda mostrar al final los PID de todas las hojas.
 *
 * Compilación: gcc -Wall -Wextra -O2 hijos.c -o hijos
 */

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define MAX_PROFUNDIDAD 128
#define MAX_HOJAS       128

typedef struct {
    pid_t ancestros[MAX_PROFUNDIDAD]; /* PID de los procesos de la cadena */
    pid_t hojas[MAX_HOJAS];           /* PID de los procesos hoja          */
} DatosCompartidos;

static int leer_entero_positivo(const char *texto, int *valor)
{
    char *fin = NULL;
    long numero;

    errno = 0;
    numero = strtol(texto, &fin, 10);
    if (errno != 0 || fin == texto || *fin != '\0' ||
        numero <= 0 || numero > INT_MAX) {
        return -1;
    }

    *valor = (int)numero;
    return 0;
}

static void esperar_hijo(pid_t pid)
{
    int estado;

    while (waitpid(pid, &estado, 0) == -1) {
        if (errno != EINTR) {
            perror("waitpid");
            return;
        }
    }
}

static int validar_argumentos(int argc, char *argv[], int *x, int *y)
{
    if (argc != 3) {
        fprintf(stderr, "Uso: %s <x> <y>\n", argv[0]);
        return -1;
    }
    if (leer_entero_positivo(argv[1], x) == -1 ||
        leer_entero_positivo(argv[2], y) == -1) {
        fprintf(stderr, "x e y deben ser enteros positivos\n");
        return -1;
    }
    if (*x > MAX_PROFUNDIDAD || *y > MAX_HOJAS) {
        fprintf(stderr, "x no puede superar %d e y no puede superar %d\n",
                MAX_PROFUNDIDAD, MAX_HOJAS);
        return -1;
    }
    return 0;
}

/* Obtiene y vincula el segmento de memoria compartida. */
static DatosCompartidos *crear_memoria(int *shmid)
{
    DatosCompartidos *shm;

    *shmid = shmget(IPC_PRIVATE, sizeof(DatosCompartidos), IPC_CREAT | 0600);
    if (*shmid == -1) {
        perror("shmget");
        exit(EXIT_FAILURE);
    }

    shm = (DatosCompartidos *)shmat(*shmid, NULL, 0);
    if (shm == (void *)-1) {
        perror("shmat");
        shmctl(*shmid, IPC_RMID, NULL);
        exit(EXIT_FAILURE);
    }

    return shm;
}

/* Proceso hoja: guarda su PID y muestra la cadena de ancestros. */
static void proceso_hoja(DatosCompartidos *shm, int j, int x)
{
    shm->hojas[j] = getpid();

    printf("Soy el subhijo %d, mi padres son: ", (int)getpid());
    for (int k = 0; k < x; k++) {
        printf("%d%s", (int)shm->ancestros[k], (k == x - 1) ? "\n" : ", ");
    }

    shmdt(shm);
    _exit(EXIT_SUCCESS);
}

/* Crea las y hojas del último proceso de la cadena vertical. */
static void crear_hojas(DatosCompartidos *shm, int x, int y)
{
    for (int j = 0; j < y; j++) {
        pid_t pid = fork();

        if (pid == -1) {
            perror("fork hoja");
            shmdt(shm);
            _exit(EXIT_FAILURE);
        }
        if (pid == 0)
            proceso_hoja(shm, j, x);
    }

    for (int j = 0; j < y; j++)
        esperar_hijo(-1); /* espera a cualquiera de sus hijas */
}

/*
 * Construye la cadena vertical.
 * Al llamarse con nivel == x, el proceso actual crea las hojas.
 */
static void crear_cadena(DatosCompartidos *shm, int nivel, int x, int y)
{
    pid_t pid;

    if (nivel == x) {
        crear_hojas(shm, x, y);
        return;
    }

    pid = fork();
    if (pid == -1) {
        perror("fork cadena");
        shmdt(shm);
        _exit(EXIT_FAILURE);
    }
    if (pid == 0) {
        shm->ancestros[nivel] = getpid();
        crear_cadena(shm, nivel + 1, x, y);
        shmdt(shm);
        _exit(EXIT_SUCCESS);
    }

    esperar_hijo(pid);
}

/* El superpadre muestra los PID de las hojas y libera la memoria. */
static void mostrar_resultado(DatosCompartidos *shm, int y, int shmid)
{
    printf("Soy el superpadre (%d): mis hijos finales son: ", (int)getpid());
    for (int j = 0; j < y; j++) {
        printf("%d%s", (int)shm->hojas[j], (j == y - 1) ? "\n" : ", ");
    }

    shmdt(shm);
    shmctl(shmid, IPC_RMID, NULL);
}

int main(int argc, char *argv[])
{
    int x, y;
    int shmid;
    DatosCompartidos *shm;

    setbuf(stdout, NULL); /* evita duplicar la salida al hacer fork() */

    if (validar_argumentos(argc, argv, &x, &y) == -1)
        return EXIT_FAILURE;

    shm = crear_memoria(&shmid);

    crear_cadena(shm, 0, x, y);
    mostrar_resultado(shm, y, shmid);

    return EXIT_SUCCESS;
}
