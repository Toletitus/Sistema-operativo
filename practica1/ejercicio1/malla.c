/*
 * Práctica 1 - Ejercicio 1a
 * Árbol de procesos en malla.
 *
 * Uso: ./malla <filas> <columnas>
 *
 * El proceso raíz crea una columna por cada proceso de la primera fila.
 * Cada proceso de una columna crea el proceso de la fila siguiente hasta
 * completar las <filas> indicadas. Cuando el árbol está construido, la raíz
 * ejecuta "pstree -c" y, a continuación, destruye el árbol de abajo hacia
 * arriba mediante SIGUSR1.
 *
 * Compilación: gcc -Wall -Wextra -O2 malla.c -o malla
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

#define MAX_PROCESOS 1000

static volatile sig_atomic_t despertar = 0;

/* Manejador vacío: sólo se utiliza para desbloquear pause(). */
static void manejador_sigusr1(int sig)
{
    (void)sig;
    despertar = 1;
}

static void instalar_manejador(int sig, void (*funcion)(int))
{
    struct sigaction accion;

    memset(&accion, 0, sizeof(accion));
    accion.sa_handler = funcion;
    sigemptyset(&accion.sa_mask);
    accion.sa_flags = 0; /* pause() debe despertarse al recibir la señal */
    if (sigaction(sig, &accion, NULL) == -1) {
        perror("sigaction");
        exit(EXIT_FAILURE);
    }
}

/* Lee un entero positivo. Devuelve 0 si es correcto y -1 si no. */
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

/* write() puede escribir menos bytes de los pedidos. */
static int escribir_todo(int fd, const void *datos, size_t cantidad)
{
    const char *p = datos;
    size_t escritos = 0;

    while (escritos < cantidad) {
        ssize_t n = write(fd, p + escritos, cantidad - escritos);
        if (n < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (n == 0)
            return -1;
        escritos += (size_t)n;
    }
    return 0;
}

/* read() también puede quedarse corto o ser interrumpido. */
static int leer_todo(int fd, void *datos, size_t cantidad)
{
    char *p = datos;
    size_t leidos = 0;

    while (leidos < cantidad) {
        ssize_t n = read(fd, p + leidos, cantidad - leidos);
        if (n < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (n == 0)
            return -1;
        leidos += (size_t)n;
    }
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

/*
 * Construye una columna a partir de la fila indicada.
 * "tubo_aviso" lo usan únicamente los procesos de la última fila para
 * avisar a la raíz de que el árbol ya está completo.
 */
static void crear_columna(int fila, int filas, int tubo_aviso)
{
    pid_t hijo = -1;

    if (fila < filas) {
        hijo = fork();
        if (hijo == -1) {
            char aviso = '1';
            perror("fork");
            /* Avisar a la raíz para que no se quede bloqueada en read(). */
            (void)escribir_todo(tubo_aviso, &aviso, 1);
            while (!despertar)
                pause();
            _exit(EXIT_FAILURE);
        }
        if (hijo == 0) {
            crear_columna(fila + 1, filas, tubo_aviso);
            _exit(EXIT_SUCCESS);
        }
    } else {
        /* Último proceso de la columna: avisa a la raíz. */
        char aviso = '1';
        if (escribir_todo(tubo_aviso, &aviso, 1) == -1)
            _exit(EXIT_FAILURE);
    }

    /* Espera a que la raíz comience la destrucción del árbol. */
    while (!despertar)
        pause();

    if (hijo > 0) {
        if (kill(hijo, SIGUSR1) == -1)
            perror("kill");
        esperar_hijo(hijo);
    }
}

/* Ejecuta "pstree -c <pid>" en un proceso auxiliar. */
static void mostrar_pstree(pid_t raiz)
{
    char pid_texto[32];
    pid_t pid;

    snprintf(pid_texto, sizeof(pid_texto), "%d", (int)raiz);

    pid = fork();
    if (pid == -1) {
        perror("fork pstree");
        return;
    }
    if (pid == 0) {
        execlp("pstree", "pstree", "-c", pid_texto, (char *)NULL);
        perror("execlp pstree");
        _exit(127);
    }

    esperar_hijo(pid);
}

int main(int argc, char *argv[])
{
    int filas;
    int columnas;
    int tubo[2];
    pid_t *hijos;
    char *avisos;
    int creados = 0;
    int i;

    setbuf(stdout, NULL); /* evita duplicar la salida al hacer fork() */

    if (argc != 3) {
        fprintf(stderr, "Uso: %s <filas> <columnas>\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (leer_entero_positivo(argv[1], &filas) == -1 ||
        leer_entero_positivo(argv[2], &columnas) == -1) {
        fprintf(stderr, "Las filas y las columnas deben ser enteros positivos\n");
        return EXIT_FAILURE;
    }
    if ((long)filas * (long)columnas > MAX_PROCESOS) {
        fprintf(stderr, "El árbol no puede superar %d procesos\n", MAX_PROCESOS);
        return EXIT_FAILURE;
    }

    if (pipe(tubo) == -1) {
        perror("pipe");
        return EXIT_FAILURE;
    }

    hijos = malloc((size_t)columnas * sizeof(*hijos));
    avisos = malloc((size_t)columnas * sizeof(*avisos));
    if (hijos == NULL || avisos == NULL) {
        perror("malloc");
        return EXIT_FAILURE;
    }

    instalar_manejador(SIGUSR1, manejador_sigusr1);

    printf("Soy Malla (%d) y voy a crear %d fila(s) x %d columna(s)\n",
           (int)getpid(), filas, columnas);

    for (i = 0; i < columnas; i++) {
        pid_t pid = fork();

        if (pid == -1) {
            perror("fork");
            break;
        }
        if (pid == 0) {
            /* Cada hijo es el primer proceso de una columna. */
            close(tubo[0]);
            crear_columna(1, filas, tubo[1]);
            _exit(EXIT_SUCCESS);
        }
        hijos[i] = pid;
        creados++;
    }

    if (creados != columnas) {
        /* Si no se pudo crear el árbol completo, se desmonta lo creado. */
        fprintf(stderr, "No se pudo crear el árbol completo\n");
        close(tubo[0]);
        close(tubo[1]);
        for (i = 0; i < creados; i++) {
            kill(hijos[i], SIGUSR1);
            esperar_hijo(hijos[i]);
        }
        free(hijos);
        free(avisos);
        return EXIT_FAILURE;
    }

    close(tubo[1]); /* la raíz sólo lee avisos */

    /* Espera un aviso por cada columna: el árbol ya está completo. */
    if (leer_todo(tubo[0], avisos, (size_t)columnas) == -1) {
        perror("read avisos");
        close(tubo[0]);
        free(hijos);
        free(avisos);
        return EXIT_FAILURE;
    }
    close(tubo[0]);

    mostrar_pstree(getpid());

    /* Destrucción de abajo hacia arriba. */
    for (i = 0; i < columnas; i++) {
        if (kill(hijos[i], SIGUSR1) == -1)
            perror("kill");
        esperar_hijo(hijos[i]);
    }

    printf("Soy Malla (%d) y me muero\n", (int)getpid());

    free(hijos);
    free(avisos);
    return EXIT_SUCCESS;
}
