/*
 * Práctica 2 - Comunicaciones en red
 * Servidor TCP concurrente. Escucha en el puerto 9999 y, por cada cliente
 * que se conecta, crea un proceso hijo que le transfiere el archivo
 * Google.html.
 *
 * Uso: ./Servidor
 *
 * Compilación: gcc -Wall -Wextra -O2 Servidor.c -o Servidor
 */

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define PUERTO      9999
#define TAM_BUFFER  1024
#define ARCHIVO     "Google.html"

static int escribir_todo(int fd, const char *datos, size_t cantidad)
{
    size_t escritos = 0;

    while (escritos < cantidad) {
        ssize_t n = write(fd, datos + escritos, cantidad - escritos);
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

/* Inicializa el socket del servidor: socket, bind y listen. */
static int inicializar_servidor(int puerto)
{
    int socket_servidor;
    int opcion = 1;
    struct sockaddr_in dir_servidor;

    socket_servidor = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_servidor < 0) {
        perror("Error al crear el socket");
        exit(EXIT_FAILURE);
    }

    if (setsockopt(socket_servidor, SOL_SOCKET, SO_REUSEADDR,
                   &opcion, sizeof(opcion)) < 0)
        perror("Aviso: no se pudo configurar SO_REUSEADDR");

    memset(&dir_servidor, 0, sizeof(dir_servidor));
    dir_servidor.sin_family = AF_INET;
    dir_servidor.sin_addr.s_addr = INADDR_ANY;
    dir_servidor.sin_port = htons((uint16_t)puerto);

    if (bind(socket_servidor, (struct sockaddr *)&dir_servidor,
             sizeof(dir_servidor)) < 0) {
        perror("Error en bind");
        close(socket_servidor);
        exit(EXIT_FAILURE);
    }

    if (listen(socket_servidor, 5) < 0) {
        perror("Error en listen");
        close(socket_servidor);
        exit(EXIT_FAILURE);
    }

    printf("Servidor iniciado y escuchando en el puerto %d...\n", puerto);
    return socket_servidor;
}

/* Abre ARCHIVO y envía su contenido al cliente. */
static int transferir_archivo(int socket_cliente)
{
    int fd_archivo;
    char buffer[TAM_BUFFER];
    ssize_t leidos;

    fd_archivo = open(ARCHIVO, O_RDONLY);
    if (fd_archivo < 0) {
        perror("Error al abrir " ARCHIVO);
        return -1;
    }

    while ((leidos = read(fd_archivo, buffer, sizeof(buffer))) != 0) {
        if (leidos < 0) {
            if (errno == EINTR)
                continue;
            perror("Error al leer " ARCHIVO);
            close(fd_archivo);
            return -1;
        }
        if (escribir_todo(socket_cliente, buffer, (size_t)leidos) == -1) {
            perror("Error al enviar datos");
            close(fd_archivo);
            return -1;
        }
    }

    close(fd_archivo);
    return 0;
}

/* Bucle principal del servidor: accept + fork por cada cliente. */
static void manejar_conexiones(int socket_servidor)
{
    int socket_cliente;
    struct sockaddr_in dir_cliente;
    socklen_t tam_dir;

    while (1) {
        tam_dir = sizeof(struct sockaddr_in);
        socket_cliente = accept(socket_servidor,
                                (struct sockaddr *)&dir_cliente, &tam_dir);
        if (socket_cliente < 0) {
            if (errno == EINTR)
                continue;
            perror("Error en accept");
            continue;
        }

        printf("Cliente conectado desde %s\n",
               inet_ntoa(dir_cliente.sin_addr));

        pid_t pid = fork();
        if (pid < 0) {
            perror("Error en fork");
            close(socket_cliente);
        } else if (pid == 0) {
            int resultado;

            close(socket_servidor);
            resultado = transferir_archivo(socket_cliente);
            close(socket_cliente);
            _exit(resultado == 0 ? EXIT_SUCCESS : EXIT_FAILURE);
        } else {
            close(socket_cliente);
        }
    }
}

/*
 * Parte opcional: descarga el HTML de Google por HTTP en un fichero
 * temporal y lo renombra a "archivo" sólo si la descarga ha funcionado.
 * Se usa cuando Google.html no existe, para no sobrescribir el que ya hay.
 */
static int descargar_html(const char *host, const char *archivo)
{
    struct addrinfo pistas;
    struct addrinfo *res = NULL;
    struct addrinfo *actual;
    struct timeval timeout;
    char peticion[256];
    char temporal[128];
    char buffer[TAM_BUFFER];
    int sock = -1;
    int fd;
    ssize_t n;
    ssize_t total = 0;

    memset(&pistas, 0, sizeof(pistas));
    pistas.ai_family = AF_INET;
    pistas.ai_socktype = SOCK_STREAM;

    if (getaddrinfo(host, "80", &pistas, &res) != 0) {
        fprintf(stderr, "No se pudo resolver %s\n", host);
        return -1;
    }

    for (actual = res; actual != NULL; actual = actual->ai_next) {
        sock = socket(actual->ai_family, actual->ai_socktype,
                      actual->ai_protocol);
        if (sock < 0)
            continue;
        if (connect(sock, actual->ai_addr, actual->ai_addrlen) == 0)
            break;
        close(sock);
        sock = -1;
    }
    freeaddrinfo(res);

    if (sock < 0) {
        perror("Error al conectar con el servidor web");
        return -1;
    }

    timeout.tv_sec = 5;
    timeout.tv_usec = 0;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));

    snprintf(peticion, sizeof(peticion),
             "GET / HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n\r\n", host);
    if (escribir_todo(sock, peticion, strlen(peticion)) == -1) {
        perror("Error al enviar la peticion HTTP");
        close(sock);
        return -1;
    }

    snprintf(temporal, sizeof(temporal), "%s.tmp", archivo);
    fd = open(temporal, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        perror("Error al crear el archivo temporal");
        close(sock);
        return -1;
    }

    while ((n = read(sock, buffer, sizeof(buffer))) != 0) {
        if (n < 0) {
            if (errno == EINTR)
                continue;
            perror("Error al leer la respuesta HTTP");
            close(fd);
            close(sock);
            unlink(temporal);
            return -1;
        }
        if (escribir_todo(fd, buffer, (size_t)n) == -1) {
            perror("Error al escribir el archivo temporal");
            close(fd);
            close(sock);
            unlink(temporal);
            return -1;
        }
        total += n;
    }

    close(fd);
    close(sock);

    if (total <= 0) {
        unlink(temporal);
        return -1;
    }
    if (rename(temporal, archivo) == -1) {
        perror("Error al renombrar el archivo descargado");
        unlink(temporal);
        return -1;
    }
    return 0;
}

int main(void)
{
    int socket_servidor;

    setbuf(stdout, NULL); /* los mensajes se ven al instante */

    /* Un cliente que cierre antes de tiempo no debe matar al servidor. */
    signal(SIGPIPE, SIG_IGN);

    /* Evitar procesos zombis: el padre no espera a los hijos. */
    {
        struct sigaction accion;
        memset(&accion, 0, sizeof(accion));
        accion.sa_handler = SIG_IGN;
        sigemptyset(&accion.sa_mask);
        sigaction(SIGCHLD, &accion, NULL);
    }

    if (access(ARCHIVO, R_OK) != 0) {
        printf("No se encuentra %s; intentando descargarlo...\n", ARCHIVO);
        if (descargar_html("www.google.com", ARCHIVO) == 0)
            printf("%s descargado correctamente\n", ARCHIVO);
        else
            printf("No se pudo descargar; se usara %s si existe\n", ARCHIVO);
    }

    socket_servidor = inicializar_servidor(PUERTO);
    manejar_conexiones(socket_servidor);
    close(socket_servidor);
    return EXIT_SUCCESS;
}
