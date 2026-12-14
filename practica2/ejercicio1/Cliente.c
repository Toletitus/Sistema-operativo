/*
 * Práctica 2 - Comunicaciones en red
 * Cliente TCP que recibe el archivo Google.html del servidor y lo muestra
 * por la salida estándar.
 *
 * Uso: ./Cliente <IP_Servidor>
 *
 * Compilación: gcc -Wall -Wextra -O2 Cliente.c -o Cliente
 */

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#define PUERTO 9999
#define TAM_BUFFER 1024

static int escribir_todo(int fd, const char *datos, ssize_t cantidad)
{
    ssize_t escritos = 0;

    while (escritos < cantidad) {
        ssize_t n = write(fd, datos + escritos, (size_t)(cantidad - escritos));
        if (n < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (n == 0)
            return -1;
        escritos += n;
    }
    return 0;
}

/* Crea el socket y se conecta al servidor. */
static int conectar(const char *ip)
{
    struct sockaddr_in servidor;
    int sock;

    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("Error en socket");
        exit(EXIT_FAILURE);
    }

    memset(&servidor, 0, sizeof(servidor));
    servidor.sin_family = AF_INET;
    servidor.sin_port = htons(PUERTO);
    if (inet_pton(AF_INET, ip, &servidor.sin_addr) != 1) {
        fprintf(stderr, "Direccion IP no valida: %s\n", ip);
        close(sock);
        exit(EXIT_FAILURE);
    }

    if (connect(sock, (struct sockaddr *)&servidor, sizeof(servidor)) < 0) {
        perror("Error en connect");
        close(sock);
        exit(EXIT_FAILURE);
    }

    return sock;
}

/* Lee lo que manda el servidor y lo escribe por la salida estándar. */
static void recibir(int sock)
{
    char buffer[TAM_BUFFER];
    ssize_t leidos;

    while ((leidos = read(sock, buffer, sizeof(buffer))) != 0) {
        if (leidos < 0) {
            if (errno == EINTR)
                continue;
            perror("Error en read");
            return;
        }
        if (escribir_todo(STDOUT_FILENO, buffer, leidos) == -1) {
            perror("Error en write");
            return;
        }
    }
}

int main(int argc, char *argv[])
{
    int sock;

    if (argc != 2) {
        fprintf(stderr, "Uso: %s IP_Servidor\n", argv[0]);
        return EXIT_FAILURE;
    }

    sock = conectar(argv[1]);
    recibir(sock);
    close(sock);
    return EXIT_SUCCESS;
}
