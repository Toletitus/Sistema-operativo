#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/wait.h>
#include <signal.h>
#include <netdb.h> //Esto es para la parte opcional del ejercicio

#define PUERTO 9999
#define TAM_BUFFER 1024
#define ARCHIVO "Google.html"

// Declaración de módulos
int inicializar_servidor(int puerto);
void manejar_conexiones(int socket_servidor);
void transferir_archivo(int socket_cliente);
// Declarar la parte opcional
int descargar_html(const char *host, const char *archivo);


/**
 * =========================================================
 * FUNCIÓN PRINCIPAL
 * =========================================================
 */
int main() {
    int socket_servidor;
    //Esto es de la parte opcional
    if (descargar_html("www.google.com", ARCHIVO) < 0){
        printf("No se pudo descargar, se usara el Google.html existente\n");
    }   
    // 1. Inicializar la infraestructura de red
    socket_servidor = inicializar_servidor(PUERTO);

    // 2. Iniciar el bucle de escucha y atención a clientes
    manejar_conexiones(socket_servidor);

    // 3. Finalización (Inalcanzable en un servidor continuo)
    close(socket_servidor);
    return 0;
}

/**
 * =========================================================
 * MÓDULO 1: Inicialización de la red (socket, bind, listen)
 * =========================================================
 */
int inicializar_servidor(int puerto) {
    int socket_servidor;
    struct sockaddr_in dir_servidor;

    // Crear el socket del servidor
    socket_servidor = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_servidor < 0) {
        perror("Error al crear el socket");
        exit(EXIT_FAILURE);
    }

    // Permitir reutilizar el puerto inmediatamente
    int opcion = 1;
    setsockopt(socket_servidor, SOL_SOCKET, SO_REUSEADDR, &opcion, sizeof(opcion));

    // Configurar la estructura de la dirección
    memset(&dir_servidor, 0, sizeof(dir_servidor));
    dir_servidor.sin_family = AF_INET;
    dir_servidor.sin_addr.s_addr = INADDR_ANY;
    dir_servidor.sin_port = htons(puerto);

    // Publicar la dirección
    if (bind(socket_servidor, (struct sockaddr *)&dir_servidor, sizeof(dir_servidor)) < 0) {
        perror("Error en bind");
        close(socket_servidor);
        exit(EXIT_FAILURE);
    }

    // Disposición para aceptar conexiones
    if (listen(socket_servidor, 5) < 0) {
        perror("Error en listen");
        close(socket_servidor);
        exit(EXIT_FAILURE);
    }

    printf("Servidor iniciado y escuchando en el puerto %d...\n", puerto);
    return socket_servidor;
}

// =========================================================
// MÓDULO 2: Bucle de concurrencia (accept y fork)
// =========================================================
void manejar_conexiones(int socket_servidor) {
    int socket_cliente;
    struct sockaddr_in dir_cliente;
    socklen_t tam_dir = sizeof(struct sockaddr_in);

    // Evitar procesos zombi
    signal(SIGCHLD, SIG_IGN);

    while (1) {
        // Bloqueo hasta petición
        socket_cliente = accept(socket_servidor, (struct sockaddr *)&dir_cliente, &tam_dir);
        if (socket_cliente < 0) {
            perror("Error en accept");
            continue;
        }

        printf("Cliente conectado desde %s\n", inet_ntoa(dir_cliente.sin_addr));

        // Concurrencia: delegar en proceso hijo
        pid_t pid = fork();
        if (pid < 0) {
            perror("Error en fork");
            close(socket_cliente);
        } else if (pid == 0) {
            // Proceso hijo: transfiere y muere
            close(socket_servidor); 
            transferir_archivo(socket_cliente);
        } else {
            // Proceso padre: libera socket cliente y sigue escuchando
            close(socket_cliente); 
        }
    }
}

// =========================================================
// MÓDULO 3: Lógica de negocio (Lectura y envío de datos)
// =========================================================
void transferir_archivo(int socket_cliente) {
    int fd_archivo = open(ARCHIVO, O_RDONLY);
    if (fd_archivo < 0) {
        perror("Error al abrir Google.html");
        close(socket_cliente);
        exit(EXIT_FAILURE);
    }

    char buffer[TAM_BUFFER];
    ssize_t leidos;

    // Transmisión del archivo
    while ((leidos = read(fd_archivo, buffer, sizeof(buffer))) > 0) {
        if (write(socket_cliente, buffer, leidos) < 0) {
            perror("Error al enviar datos");
            break;
        }
    }

    close(fd_archivo);
    close(socket_cliente);
    exit(EXIT_SUCCESS);
}

// =============================================================
// MODULO 4: Ejercicio opcional 
// =============================================================

int descargar_html(const char *host, const char *archivo) {
    struct addrinfo pistas, *res;
    memset(&pistas, 0, sizeof(pistas));
    pistas.ai_family = AF_INET;
    pistas.ai_socktype = SOCK_STREAM;

    if (getaddrinfo(host, "80", &pistas, &res) != 0) {
        fprintf(stderr, "No se pudo resolver %s\n", host);
        return -1;
    }

    int sock = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (sock < 0 || connect(sock, res->ai_addr, res->ai_addrlen) < 0) {
        perror("Error al conectar con el servidor web");
        if (sock >= 0)
            close(sock);
        freeaddrinfo(res);
        return -1;
    }
    freeaddrinfo(res);

    char peticion[256];
    snprintf(peticion, sizeof(peticion),
             "GET / HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n\r\n", host);
    write(sock, peticion, strlen(peticion));

    char temporal[64];
    snprintf(temporal, sizeof(temporal), "%s.tmp", archivo);
    int fd = open(temporal, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        perror("Error al crear el archivo");
        close(sock);
        return -1;
    }

    char buffer[TAM_BUFFER];
    ssize_t n, total = 0;
    while ((n = read(sock, buffer, sizeof(buffer))) > 0) {
        write(fd, buffer, n);
        total += n;
    }
    close(fd);
    close(sock);

    if (total <= 0) {
        unlink(temporal);
        return -1;
    }
    rename(temporal, archivo);
    return 0;
}