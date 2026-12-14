/*
 * Práctica 1 - Ejercicio 1b
 * Árbol de procesos y señales.
 *
 * Uso: ./ejec <segundos>
 *
 * Árbol de procesos:
 *
 *   ejec
 *    └── A
 *        └── B
 *            ├── X
 *            ├── Y
 *            └── Z
 *
 * Z programa una alarma con los segundos indicados (no usa sleep()).
 * Cuando salta la alarma, Z avisa a A; A ejecuta "pstree" y ordena a B
 * iniciar la destrucción del árbol. Los procesos mueren en el orden
 * Z, Y, X, B, A y ejec, de modo que ningún padre muere antes que su hijo.
 *
 * Compilación: gcc -Wall -Wextra -O2 ejec.c -o ejec
 */

#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile sig_atomic_t a_despertar = 0;
static volatile sig_atomic_t b_despertar = 0;
static volatile sig_atomic_t hoja_terminar = 0;

static pid_t pid_ejec;
static pid_t pid_a;
static int segundos;

static void instalar_manejador(int sig, void (*funcion)(int))
{
    struct sigaction accion;

    memset(&accion, 0, sizeof(accion));
    accion.sa_handler = funcion;
    sigemptyset(&accion.sa_mask);
    accion.sa_flags = 0;
    if (sigaction(sig, &accion, NULL) == -1) {
        perror("sigaction");
        exit(EXIT_FAILURE);
    }
}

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

/* --- manejadores de señal (sólo usan funciones seguras) --- */

static void despertar_a(int sig)
{
    (void)sig;
    a_despertar = 1;
}

static void despertar_b(int sig)
{
    (void)sig;
    b_despertar = 1;
}

static void terminar_hoja(int sig)
{
    (void)sig;
    hoja_terminar = 1;
}

/* Al saltar la alarma, Z avisa a A de que debe ejecutar pstree. */
static void alarma_de_z(int sig)
{
    (void)sig;
    if (kill(pid_a, SIGUSR1) == -1) {
        /* No se puede hacer mucho más dentro de un manejador. */
    }
}

/* --- procesos --- */

static void proceso_hoja(const char *nombre, int es_z)
{
    hoja_terminar = 0;

    instalar_manejador(SIGUSR2, terminar_hoja);

    printf("Soy el proceso %s: mi pid es %d. Mi padre es %d. "
           "Mi abuelo es %d. Mi bisabuelo es %d\n",
           nombre, (int)getpid(), (int)getppid(), (int)pid_a, (int)pid_ejec);

    if (es_z) {
        instalar_manejador(SIGALRM, alarma_de_z);
        alarm((unsigned int)segundos);
    }

    while (!hoja_terminar)
        pause();

    printf("Soy %s (%d) y muero\n", nombre, (int)getpid());
}

static void proceso_b(void)
{
    pid_t pid_x, pid_y, pid_z;

    b_despertar = 0;
    instalar_manejador(SIGUSR1, despertar_b);

    printf("Soy el proceso B: mi pid es %d. Mi padre es %d. Mi abuelo es %d\n",
           (int)getpid(), (int)getppid(), (int)pid_ejec);

    pid_x = fork();
    if (pid_x == -1) {
        perror("fork X");
        _exit(EXIT_FAILURE);
    }
    if (pid_x == 0) {
        proceso_hoja("X", 0);
        _exit(EXIT_SUCCESS);
    }

    pid_y = fork();
    if (pid_y == -1) {
        perror("fork Y");
        _exit(EXIT_FAILURE);
    }
    if (pid_y == 0) {
        proceso_hoja("Y", 0);
        _exit(EXIT_SUCCESS);
    }

    pid_z = fork();
    if (pid_z == -1) {
        perror("fork Z");
        _exit(EXIT_FAILURE);
    }
    if (pid_z == 0) {
        proceso_hoja("Z", 1);
        _exit(EXIT_SUCCESS);
    }

    /* Espera la orden de A para iniciar la destrucción. */
    while (!b_despertar)
        pause();

    /* Orden de muerte exigido: Z, Y, X. */
    if (kill(pid_z, SIGUSR2) == -1)
        perror("kill Z");
    esperar_hijo(pid_z);

    if (kill(pid_y, SIGUSR2) == -1)
        perror("kill Y");
    esperar_hijo(pid_y);

    if (kill(pid_x, SIGUSR2) == -1)
        perror("kill X");
    esperar_hijo(pid_x);

    printf("Soy B (%d) y muero\n", (int)getpid());
    _exit(EXIT_SUCCESS);
}

static void proceso_a(void)
{
    pid_t pid_b;
    pid_t pid_pstree;
    char pid_texto[32];

    pid_a = getpid();
    a_despertar = 0;
    instalar_manejador(SIGUSR1, despertar_a);

    printf("Soy el proceso A: mi pid es %d. Mi padre es %d\n",
           (int)getpid(), (int)getppid());

    pid_b = fork();
    if (pid_b == -1) {
        perror("fork B");
        _exit(EXIT_FAILURE);
    }
    if (pid_b == 0) {
        proceso_b();
        _exit(EXIT_SUCCESS);
    }

    /* Espera a que Z envíe la señal tras saltar su alarma. */
    while (!a_despertar)
        pause();

    /* A ejecuta pstree en un hijo para no reemplazar su propia imagen. */
    snprintf(pid_texto, sizeof(pid_texto), "%d", (int)pid_ejec);
    pid_pstree = fork();
    if (pid_pstree == -1) {
        perror("fork pstree");
    } else if (pid_pstree == 0) {
        execlp("pstree", "pstree", "-c", pid_texto, (char *)NULL);
        perror("execlp pstree");
        _exit(127);
    } else {
        esperar_hijo(pid_pstree);
    }

    /* A ordena a B destruir el árbol. */
    if (kill(pid_b, SIGUSR1) == -1)
        perror("kill B");
    esperar_hijo(pid_b);

    printf("Soy A (%d) y muero\n", (int)getpid());
    _exit(EXIT_SUCCESS);
}

int main(int argc, char *argv[])
{
    pid_t pid;

    setbuf(stdout, NULL);

    if (argc != 2) {
        fprintf(stderr, "Uso: %s <segundos>\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (leer_entero_positivo(argv[1], &segundos) == -1) {
        fprintf(stderr, "Los segundos deben ser un entero positivo\n");
        return EXIT_FAILURE;
    }

    pid_ejec = getpid();
    printf("Soy el proceso ejec: mi pid es %d\n", (int)pid_ejec);

    pid = fork();
    if (pid == -1) {
        perror("fork A");
        return EXIT_FAILURE;
    }
    if (pid == 0) {
        proceso_a();
        _exit(EXIT_SUCCESS);
    }

    pid_a = pid;
    esperar_hijo(pid_a);

    printf("Soy ejec (%d) y muero\n", (int)getpid());
    return EXIT_SUCCESS;
}
