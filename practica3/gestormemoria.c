/*
 * Práctica 3 - Sistemas Operativos 2026/2027
 * Simulación de gestión de memoria con particiones dinámicas.
 * Algoritmos: peor hueco y mejor hueco.
 *
 * Compilar: gcc -Wall -o gestormemoria gestormemoria.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MEMORIA_TOTAL    2000        /* memoria total del sistema        */
#define UNIDAD           100         /* unidad mínima de asignación      */
#define MAX_PROCESOS     100
#define MAX_PARTICIONES  (2 * MAX_PROCESOS + 2)
#define MAX_NOMBRE       16
#define FICHERO_SALIDA   "particiones.txt"
#define HUECO            "hueco"

#define PEOR_HUECO   1
#define MEJOR_HUECO  2

/* Estados de un proceso durante la simulación */
#define PENDIENTE  0     /* aún no ha llegado        */
#define EN_ESPERA  1     /* ha llegado, no cabe aún  */
#define EN_MEMORIA 2
#define TERMINADO  3

typedef struct {
    char nombre[MAX_NOMBRE];
    int llegada;
    int memoria;         /* ya redondeada a múltiplo de UNIDAD */
    int duracion;
    int fin;             /* instante en que termina            */
    int estado;
} Proceso;

typedef struct {
    int inicio;
    char estado[MAX_NOMBRE];   /* "hueco" o nombre del proceso */
    int tamano;
} Particion;

typedef struct {
    Particion lista[MAX_PARTICIONES];   /* ordenadas por dirección */
    int n;
} Memoria;


/* ------------------------------------------------------------ ENTRADA */
int redondear(int memoria)
{
    return ((memoria + UNIDAD - 1) / UNIDAD) * UNIDAD;
}

/* Lee el fichero y devuelve el nº de procesos leídos (-1 si no existe) */
int leer_procesos(const char *ruta, Proceso procesos[])
{
    FILE *f = fopen(ruta, "r");
    char nombre[MAX_NOMBRE];
    int llegada, memoria, duracion;
    int n = 0;

    if (f == NULL)
        return -1;
    while (n < MAX_PROCESOS &&
           fscanf(f, "%15s %d %d %d", nombre, &llegada, &memoria, &duracion) == 4) {
        if (redondear(memoria) > MEMORIA_TOTAL) {
            printf("AVISO: %s necesita mas memoria que la total. Se descarta.\n", nombre);
            continue;
        }
        strcpy(procesos[n].nombre, nombre);
        procesos[n].llegada  = llegada;
        procesos[n].memoria  = redondear(memoria);
        procesos[n].duracion = duracion > 0 ? duracion : 1;
        procesos[n].fin      = -1;
        procesos[n].estado   = PENDIENTE;
        n++;
    }
    fclose(f);
    return n;
}

/* Ordenación por inserción (estable) según el instante de llegada */
void ordenar_procesos(Proceso procesos[], int n)
{
    int i, j;
    Proceso aux;

    for (i = 1; i < n; i++) {
        aux = procesos[i];
        j = i - 1;
        while (j >= 0 && procesos[j].llegada > aux.llegada) {
            procesos[j + 1] = procesos[j];
            j--;
        }
        procesos[j + 1] = aux;
    }
}


/* ------------------------------------------ ESTRUCTURA DE PARTICIONES */
void crear_memoria(Memoria *mem)
{
    mem->n = 1;
    mem->lista[0].inicio = 0;
    strcpy(mem->lista[0].estado, HUECO);
    mem->lista[0].tamano = MEMORIA_TOTAL;
}

/* Devuelve el índice del hueco elegido o -1 si el proceso no cabe */
int buscar_hueco(const Memoria *mem, int tamano, int algoritmo)
{
    int i, elegido = -1;

    for (i = 0; i < mem->n; i++) {
        if (strcmp(mem->lista[i].estado, HUECO) != 0 || mem->lista[i].tamano < tamano)
            continue;
        if (elegido == -1)
            elegido = i;
        else if (algoritmo == PEOR_HUECO &&
                 mem->lista[i].tamano > mem->lista[elegido].tamano)
            elegido = i;
        else if (algoritmo == MEJOR_HUECO &&
                 mem->lista[i].tamano < mem->lista[elegido].tamano)
            elegido = i;
    }
    return elegido;
}

/* Inserta una partición en la posición pos desplazando las siguientes */
void insertar_particion(Memoria *mem, int pos, Particion p)
{
    int i;

    if (mem->n >= MAX_PARTICIONES)
        return;
    for (i = mem->n; i > pos; i--)
        mem->lista[i] = mem->lista[i - 1];
    mem->lista[pos] = p;
    mem->n++;
}

/* Elimina la partición de la posición pos */
void eliminar_particion(Memoria *mem, int pos)
{
    int i;

    for (i = pos; i < mem->n - 1; i++)
        mem->lista[i] = mem->lista[i + 1];
    mem->n--;
}

/* Coloca el proceso al inicio del hueco y deja el resto como hueco */
void asignar(Memoria *mem, int indice, const Proceso *proceso)
{
    int inicio = mem->lista[indice].inicio;
    int resto  = mem->lista[indice].tamano - proceso->memoria;
    Particion nuevo;

    strcpy(mem->lista[indice].estado, proceso->nombre);
    mem->lista[indice].tamano = proceso->memoria;
    if (resto > 0) {
        nuevo.inicio = inicio + proceso->memoria;
        strcpy(nuevo.estado, HUECO);
        nuevo.tamano = resto;
        insertar_particion(mem, indice + 1, nuevo);
    }
}

/* Une los huecos que han quedado contiguos */
void fusionar_huecos(Memoria *mem)
{
    int i = 0;

    while (i < mem->n - 1) {
        if (strcmp(mem->lista[i].estado, HUECO) == 0 &&
            strcmp(mem->lista[i + 1].estado, HUECO) == 0) {
            mem->lista[i].tamano += mem->lista[i + 1].tamano;
            eliminar_particion(mem, i + 1);
        } else {
            i++;
        }
    }
}

/* Convierte la partición del proceso en hueco y fusiona vecinos */
void liberar(Memoria *mem, const char *nombre)
{
    int i;

    for (i = 0; i < mem->n; i++)
        if (strcmp(mem->lista[i].estado, nombre) == 0)
            strcpy(mem->lista[i].estado, HUECO);
    fusionar_huecos(mem);
}


/* ------------------------------------------------------------- SALIDA */
/* Escribe: instante [inicio estado tamaño] [inicio estado tamaño] ... */
void escribir_estado(FILE *f, int instante, const Memoria *mem)
{
    int i;

    fprintf(f, "%d", instante);
    for (i = 0; i < mem->n; i++)
        fprintf(f, " [%d %s %d]", mem->lista[i].inicio,
                mem->lista[i].estado, mem->lista[i].tamano);
    fprintf(f, "\n");
}

/* Dibuja la memoria como una barra: cada UNIDAD = 4 caracteres */
void dibujar(int instante, const Memoria *mem)
{
    int i, ancho, largo, desde, j;
    char celda[512];
    int es_hueco;

    printf("t=%-3d |", instante);
    for (i = 0; i < mem->n; i++) {
        es_hueco = (strcmp(mem->lista[i].estado, HUECO) == 0);
        ancho = mem->lista[i].tamano / UNIDAD * 4 - 1;
        if (ancho < 3)
            ancho = 3;
        if (!es_hueco) {
            largo = (int)strlen(mem->lista[i].estado);
            /* La partición debe ser lo bastante ancha para su nombre. */
            if (ancho < largo + 2)
                ancho = largo + 2;
        }
        if (ancho >= (int)sizeof(celda))
            ancho = (int)sizeof(celda) - 1;
        for (j = 0; j < ancho; j++)
            celda[j] = es_hueco ? '.' : ' ';
        celda[ancho] = '\0';
        if (!es_hueco) {                       /* nombre centrado */
            largo = (int)strlen(mem->lista[i].estado);
            desde = (ancho - largo) / 2;
            memcpy(celda + desde, mem->lista[i].estado, largo);
        }
        printf("%s|", celda);
    }
    printf("\n");
}


/* --------------------------------------------------------- SIMULACIÓN */
/* Libera los procesos que terminan en este instante */
int procesar_salidas(Memoria *mem, Proceso procesos[], int n,
                     int instante, int *terminados)
{
    int i, cambio = 0;

    for (i = 0; i < n; i++) {
        if (procesos[i].estado == EN_MEMORIA && procesos[i].fin == instante) {
            liberar(mem, procesos[i].nombre);
            procesos[i].estado = TERMINADO;
            (*terminados)++;
            cambio = 1;
        }
    }
    return cambio;
}

/* Añade a la cola de espera los procesos que llegan en este instante */
void procesar_llegadas(Proceso procesos[], int n, int instante,
                       int cola[], int *fin_cola, int *siguiente)
{
    while (*siguiente < n && procesos[*siguiente].llegada <= instante) {
        procesos[*siguiente].estado = EN_ESPERA;
        cola[(*fin_cola)++] = *siguiente;
        (*siguiente)++;
    }
}

/* Intenta cargar procesos de la cola de espera (orden FIFO) */
int cargar_procesos(Memoria *mem, Proceso procesos[], int cola[],
                    int *cabeza, int fin_cola, int instante, int algoritmo)
{
    int cambio = 0, indice;
    Proceso *p;

    while (*cabeza < fin_cola) {
        p = &procesos[cola[*cabeza]];
        indice = buscar_hueco(mem, p->memoria, algoritmo);
        if (indice == -1)
            break;                         /* no cabe: sigue esperando */
        asignar(mem, indice, p);
        p->fin = instante + p->duracion;
        p->estado = EN_MEMORIA;
        (*cabeza)++;
        cambio = 1;
    }
    return cambio;
}

/* Bucle principal: avanza el tiempo y registra cada cambio de memoria */
void simular(Proceso procesos[], int n, int algoritmo, FILE *salida)
{
    Memoria mem;
    int cola[MAX_PROCESOS];
    int cabeza = 0, fin_cola = 0, siguiente = 0;
    int terminados = 0, instante = 0;
    int cambio_salida, cambio_carga;

    crear_memoria(&mem);
    while (terminados < n) {
        cambio_salida = procesar_salidas(&mem, procesos, n, instante, &terminados);
        procesar_llegadas(procesos, n, instante, cola, &fin_cola, &siguiente);
        cambio_carga = cargar_procesos(&mem, procesos, cola, &cabeza,
                                       fin_cola, instante, algoritmo);
        if (cambio_salida || cambio_carga) {
            escribir_estado(salida, instante, &mem);
            dibujar(instante, &mem);
        }
        instante++;
    }
}


/* --------------------------------------------------------------- MENÚ */
int mostrar_menu(void)
{
    char linea[64];
    char *fin;
    long opcion;

    printf("\n=== GESTOR DE MEMORIA (particiones dinamicas) ===\n");
    printf("1. Peor hueco\n");
    printf("2. Mejor hueco\n");
    printf("0. Salir\n");
    printf("Elige una opcion: ");
    if (fgets(linea, sizeof(linea), stdin) == NULL)
        return 0;

    opcion = strtol(linea, &fin, 10);
    if (fin == linea || (*fin != '\n' && *fin != '\0'))
        return -1;
    return (int)opcion;
}

int main(void)
{
    Proceso procesos[MAX_PROCESOS];
    char ruta[128];
    FILE *salida;
    int opcion, n;

    for (;;) {
        opcion = mostrar_menu();
        if (opcion == 0)
            break;
        if (opcion != PEOR_HUECO && opcion != MEJOR_HUECO) {
            printf("Opcion no valida.\n");
            continue;
        }
        printf("Fichero de procesos [procesos.txt]: ");
        if (fgets(ruta, sizeof(ruta), stdin) == NULL)
            break;
        ruta[strcspn(ruta, "\n")] = '\0';
        if (ruta[0] == '\0')
            strcpy(ruta, "procesos.txt");

        n = leer_procesos(ruta, procesos);
        if (n < 0) {
            printf("No se encuentra el fichero %s\n", ruta);
            continue;
        }
        if (n == 0) {
            printf("El fichero %s no contiene procesos validos\n", ruta);
            continue;
        }
        ordenar_procesos(procesos, n);

        salida = fopen(FICHERO_SALIDA, "w");
        if (salida == NULL) {
            printf("No se puede crear %s\n", FICHERO_SALIDA);
            continue;
        }
        simular(procesos, n, opcion, salida);
        fclose(salida);
        printf("\nResultado guardado en %s\n", FICHERO_SALIDA);
    }
    return 0;
}
