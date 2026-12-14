/*
 * Práctica 1 - Ejercicio 2
 * División de un archivo en trozos mediante tuberías.
 *
 * Uso: ./hacha <archivo> <tamaño>
 *
 * El proceso padre lee el archivo original y envía cada trozo a un hijo a
 * través de una tubería. Cada hijo crea el archivo <archivo>.h00, .h01, ...
 * y escribe en él los datos recibidos.
 *
 * Las operaciones de entrada/salida se hacen con open/read/write/lseek
 * (no se utilizan printf ni scanf).
 *
 * Compilación: gcc -Wall -Wextra -O2 hacha.c -o hacha
 */

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define TAM_BUFFER 4096

static void imprimir_error(const char *texto)
{
    size_t longitud = strlen(texto);
    ssize_t escritos;

    do {
        escritos = write(STDERR_FILENO, texto, longitud);
    } while (escritos == -1 && errno == EINTR);

    (void)escritos;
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
            break; /* fin de archivo */
        leidos += (size_t)n;
    }
    return (int)leidos;
}

/*
 * Genera el nombre de destino: <original>.h00, <original>.h01, ...
 * El número tiene siempre al menos dos cifras.
 * Devuelve 0 si el nombre cabe en el buffer y -1 en caso contrario.
 */
static int nombre_trozo(char *destino, size_t capacidad,
                        const char *original, unsigned long indice)
{
    size_t longitud = strlen(original);
    size_t pos = 0;
    char digitos[32];
    int numero_digitos = 0;
    int cifras_minimas;
    unsigned long valor = indice;

    do {
        digitos[numero_digitos++] = (char)('0' + (valor % 10));
        valor /= 10;
    } while (valor > 0 && numero_digitos < (int)sizeof(digitos));

    cifras_minimas = numero_digitos < 2 ? 2 : numero_digitos;

    /* nombre + ".h" + cifras + '\0' */
    if (longitud + 2 + (size_t)cifras_minimas + 1 > capacidad)
        return -1;

    memcpy(destino, original, longitud);
    pos = longitud;
    destino[pos++] = '.';
    destino[pos++] = 'h';

    while (numero_digitos < 2)
        digitos[numero_digitos++] = '0';

    while (numero_digitos > 0)
        destino[pos++] = digitos[--numero_digitos];

    destino[pos] = '\0';
    return 0;
}

/* Proceso hijo: lee el trozo de la tubería y lo escribe en su archivo. */
static void proceso_hijo(int tubo_lectura, const char *original, unsigned long indice)
{
    char nombre[4096];
    char buffer[TAM_BUFFER];
    ssize_t leidos;
    int fd_destino;

    if (nombre_trozo(nombre, sizeof(nombre), original, indice) == -1)
        _exit(EXIT_FAILURE);

    fd_destino = open(nombre, O_CREAT | O_WRONLY | O_TRUNC, 0666);
    if (fd_destino == -1) {
        imprimir_error("Error al crear el archivo de destino\n");
        _exit(EXIT_FAILURE);
    }

    while ((leidos = read(tubo_lectura, buffer, sizeof(buffer))) != 0) {
        if (leidos < 0) {
            if (errno == EINTR)
                continue;
            imprimir_error("Error al leer de la tuberia\n");
            close(fd_destino);
            _exit(EXIT_FAILURE);
        }
        if (escribir_todo(fd_destino, buffer, (size_t)leidos) == -1) {
            imprimir_error("Error al escribir en el archivo de destino\n");
            close(fd_destino);
            _exit(EXIT_FAILURE);
        }
    }

    close(fd_destino);
    _exit(EXIT_SUCCESS);
}

/* Proceso padre: envía como máximo "tamano" bytes al hijo. */
static int proceso_padre(int tubo_escritura, int fd_origen, int tamano)
{
    char buffer[TAM_BUFFER];
    int restantes = tamano;

    while (restantes > 0) {
        size_t a_leer = (size_t)restantes < sizeof(buffer) ? (size_t)restantes : sizeof(buffer);
        int leidos = leer_todo(fd_origen, buffer, a_leer);

        if (leidos < 0) {
            imprimir_error("Error al leer el archivo original\n");
            close(tubo_escritura);
            return -1;
        }
        if (leidos == 0)
            break; /* el archivo original se ha terminado */

        if (escribir_todo(tubo_escritura, buffer, (size_t)leidos) == -1) {
            imprimir_error("Error al escribir en la tuberia\n");
            close(tubo_escritura);
            return -1;
        }
        restantes -= leidos;
    }

    close(tubo_escritura);
    return 0;
}

/* Crea un trozo. Devuelve 0 si todo va bien y -1 si hay error. */
static int crear_trozo(int fd_origen, const char *original,
                       int tamano, unsigned long indice)
{
    int tubo[2];
    pid_t pid;
    int estado;
    int resultado;

    if (pipe(tubo) == -1) {
        imprimir_error("Error al crear la tuberia\n");
        return -1;
    }

    pid = fork();
    if (pid == -1) {
        imprimir_error("Error al crear el proceso hijo\n");
        close(tubo[0]);
        close(tubo[1]);
        return -1;
    }

    if (pid == 0) {
        close(tubo[1]);
        proceso_hijo(tubo[0], original, indice);
        _exit(EXIT_SUCCESS); /* inalcanzable */
    }

    close(tubo[0]);
    resultado = proceso_padre(tubo[1], fd_origen, tamano);

    while (waitpid(pid, &estado, 0) == -1) {
        if (errno != EINTR) {
            imprimir_error("Error al esperar al proceso hijo\n");
            return -1;
        }
    }

    if (resultado == -1)
        return -1;
    if (!WIFEXITED(estado) || WEXITSTATUS(estado) != EXIT_SUCCESS)
        return -1;
    return 0;
}

int main(int argc, char *argv[])
{
    int fd_origen;
    int tamano;
    off_t total;
    off_t trozos;
    off_t i;

    /* Si un hijo muere, el padre no debe morir por SIGPIPE. */
    signal(SIGPIPE, SIG_IGN);

    if (argc != 3) {
        imprimir_error("Uso: ./hacha <archivo> <tamano>\n");
        return EXIT_FAILURE;
    }
    if (leer_entero_positivo(argv[2], &tamano) == -1) {
        imprimir_error("El tamano debe ser un entero positivo\n");
        return EXIT_FAILURE;
    }

    fd_origen = open(argv[1], O_RDONLY);
    if (fd_origen == -1) {
        imprimir_error("Error al abrir el archivo original\n");
        return EXIT_FAILURE;
    }

    total = lseek(fd_origen, 0, SEEK_END);
    if (total == (off_t)-1 || lseek(fd_origen, 0, SEEK_SET) == (off_t)-1) {
        imprimir_error("Error al medir el archivo original\n");
        close(fd_origen);
        return EXIT_FAILURE;
    }

    if (total == 0) {
        imprimir_error("El archivo original esta vacio\n");
        close(fd_origen);
        return EXIT_SUCCESS;
    }

    trozos = total / tamano;
    if (total % tamano != 0)
        trozos++;

    for (i = 0; i < trozos; i++) {
        if (crear_trozo(fd_origen, argv[1], tamano, (unsigned long)i) == -1) {
            imprimir_error("No se pudo crear uno de los trozos\n");
            close(fd_origen);
            return EXIT_FAILURE;
        }
    }

    close(fd_origen);
    return EXIT_SUCCESS;
}
