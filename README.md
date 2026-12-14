# Sistemas Operativos — Prácticas

Repositorio con las prácticas de la asignatura **Sistemas Operativos** de la
Universidad de Alicante. Incluye ejercicios de procesos, señales, tuberías,
memoria compartida, sockets, concurrencia y gestión de memoria.

- **Autor:** [Toletitus](https://github.com/Toletitus)
- **Asignatura:** Sistemas Operativos (curso 2026/2027)
- **Lenguajes:** C, C-- (JBACI)
- **Entorno:** Linux

## Contenido

| Práctica | Ejercicio | Programa | Tema |
| --- | --- | --- | --- |
| 1 | 1a | `malla.c` | Árbol de procesos con `fork` y `pstree` |
| 1 | 1b | `ejec.c` | Señales, alarmas y destrucción ordenada del árbol |
| 1 | 2 | `hacha.c` | Tuberías y división de archivos |
| 1 | 3 | `hijos.c` | Memoria compartida (`shmget`/`shmat`) |
| 2 | 1 | `Cliente.c` / `Servidor.c` | Sockets TCP concurrentes |
| 2 | 2 | `productor-consumidor.cm` | Semáforos en JBACI |
| 3 | — | `gestormemoria.c` | Particiones dinámicas: peor y mejor hueco |

## Estructura del repositorio

```text
.
├── Makefile
├── README.md
├── practica1
│   ├── Makefile
│   ├── ejercicio1
│   │   ├── Dockerfile
│   │   ├── ejec.c
│   │   ├── malla.c
│   │   └── run-malla-docker.sh
│   ├── ejercicio2
│   │   └── hacha.c
│   └── ejercicio3
│       └── hijos.c
├── practica2
│   ├── Makefile
│   ├── ejercicio1
│   │   ├── Cliente.c
│   │   ├── Google.html
│   │   └── Servidor.c
│   └── ejercicio2
│       └── productor-consumidor.cm
└── practica3
    ├── Makefile
    ├── gestormemoria.c
    └── procesos.txt
```

Los ejecutables se generan en los directorios `bin/` de cada práctica y no se
suben al repositorio.

## Requisitos

- `gcc` y `make`
- `pstree` (paquete `psmisc`), necesario para `malla` y `ejec`
- JBACI y Java para el ejercicio de concurrencia de la práctica 2
- Opcional: Docker, para ejecutar `malla` en un contenedor aislado

## Compilación

Desde la raíz del repositorio:

```bash
make
```

También se puede compilar una práctica concreta:

```bash
make -C practica1
make -C practica2
make -C practica3
```

Y limpiar los ejecutables generados:

```bash
make clean
```

## Práctica 1: procesos, señales, tuberías y memoria compartida

### Ejercicio 1a — `malla.c`

Crea un árbol de procesos en forma de malla. Recibe el número de **filas** y de
**columnas**:

```bash
./practica1/bin/malla <filas> <columnas>
```

Ejemplo:

```bash
./practica1/bin/malla 3 2
```

El proceso raíz crea los procesos de la primera fila (uno por columna). Cada
proceso de una columna crea el de la fila siguiente hasta completar las filas
indicadas. Cuando el árbol está construido, la raíz ejecuta `pstree -c` y
después lo destruye de abajo hacia arriba con `SIGUSR1`. Los procesos de la
última fila avisan a la raíz mediante una tubería para que `pstree` se ejecute
cuando el árbol ya está completo.

### Ejercicio 1b — `ejec.c`

Genera el árbol `ejec → A → B → {X, Y, Z}` y recibe el número de segundos:

```bash
./practica1/bin/ejec <segundos>
```

Ejemplo:

```bash
./practica1/bin/ejec 5
```

El proceso **Z** programa una alarma con `alarm()` (no usa `sleep()`). Cuando
salta la alarma, Z envía una señal a **A**; A ejecuta `pstree` en un proceso
auxiliar y ordena a **B** que comience la destrucción. El orden de muerte es
`Z`, `Y`, `X`, `B`, `A`, `ejec`, de forma que ningún padre muere antes que sus
hijos.

### Ejercicio 2 — `hacha.c`

Divide un archivo en trozos de tamaño fijo:

```bash
./practica1/bin/hacha <archivo> <tamaño>
```

Ejemplo:

```bash
cd practica1/ejercicio2
printf 'ABCDEFGHIJ' > ejemplo.txt
../bin/hacha ejemplo.txt 3
ls ejemplo.txt.h*
```

Se generan `ejemplo.txt.h00`, `ejemplo.txt.h01`, etc. El padre lee el archivo
original y envía cada trozo por una tubería a un hijo; cada hijo crea y escribe
su archivo. La entrada/salida se realiza con `open`, `read`, `write` y
`lseek`, sin usar `printf` ni `scanf`.

### Ejercicio 3 — `hijos.c`

Crea una cadena vertical de procesos y, al final, un conjunto de hojas:

```bash
./practica1/bin/hijos <x> <y>
```

Ejemplo:

```bash
./practica1/bin/hijos 3 2
```

`x` es el número de procesos de la cadena vertical (sin contar al superpadre) e
`y` es el número de hojas que crea el último proceso de la cadena. Los PID se
guardan en un segmento de memoria compartida. Las hojas muestran su cadena de
ancestros y el superpadre muestra los PID de todas las hojas al final.

### Ejecución segura de `malla` con Docker (opcional)

El directorio `practica1/ejercicio1` incluye un `Dockerfile` y un script para
probar `malla` con límites de procesos y memoria. Se ejecuta desde esa carpeta:

```bash
cd practica1/ejercicio1
./run-malla-docker.sh 3 2
```

## Práctica 2: comunicaciones en red y concurrencia

### Ejercicio 1 — cliente y servidor TCP

El servidor escucha en el puerto `9999` y transfiere el archivo
`Google.html`. Por cada cliente crea un proceso hijo, de modo que puede atender
varias conexiones. El cliente recibe el archivo y lo escribe por la salida
estándar.

Compilar y ejecutar (el servidor debe lanzarse desde la carpeta que contiene
`Google.html`):

```bash
make -C practica2

cd practica2/ejercicio1
../bin/Servidor
```

En otra terminal:

```bash
cd practica2/ejercicio1
../bin/Cliente 127.0.0.1 > copia.html
```

El servidor se queda escuchando hasta que se interrumpe con `Ctrl+C`. Si
`Google.html` no existe, el servidor intenta descargarlo de `www.google.com`
antes de arrancar; si ya existe, no lo sobrescribe.

### Ejercicio 2 — productor-consumidor en JBACI

El archivo `practica2/ejercicio2/productor-consumidor.cm` implementa el problema
del productor-consumidor con un buffer circular limitado, dos productores y dos
consumidores. Usa:

- un semáforo `vacios` para contar huecos libres,
- un semáforo `llenos` para contar elementos disponibles,
- un semáforo binario `mutex` para la exclusión mutua.

Para ejecutarlo, abrir el archivo con JBACI y lanzar la simulación. El programa
muestra por pantalla las operaciones de producción y consumo junto con el
número de elementos ocupados.

## Práctica 3: gestión de memoria

`gestormemoria.c` simula la gestión de memoria con particiones dinámicas. La
memoria total es de `2000` unidades y la unidad mínima de asignación es `100`.

El programa recibe un archivo con una línea por proceso:

```text
<Proceso> <Instante_llegada> <Memoria_requerida> <Tiempo_de_ejecución>
```

El archivo de ejemplo `practica3/procesos.txt` contiene:

```text
P1 0 300 5
P2 1 200 4
P3 2 500 6
P4 3 400 3
P5 4 700 5
P6 5 300 4
P7 6 600 2
```

Compilar y ejecutar:

```bash
make -C practica3
cd practica3
./bin/gestormemoria
```

El menú permite elegir **peor hueco** o **mejor hueco**. El resultado se guarda
en `particiones.txt` con el formato:

```text
instante [inicio estado tamaño] [inicio estado tamaño] ...
```

Ejemplo:

```text
0 [0 P1 300] [300 hueco 1700]
1 [0 P1 300] [300 P2 200] [500 hueco 1500]
```

Además, el programa dibuja el estado de la memoria por la salida estándar para
facilitar la comprobación visual.

## Conceptos trabajados

- Creación y jerarquía de procesos con `fork`, `wait` y `waitpid`.
- Sustitución de imagen con `exec`.
- Señales (`signal`, `sigaction`, `kill`, `alarm`, `pause`).
- Tuberías (`pipe`) para comunicación entre procesos.
- Memoria compartida System V (`shmget`, `shmat`, `shmdt`, `shmctl`).
- Sockets TCP (`socket`, `bind`, `listen`, `accept`, `connect`).
- Concurrencia y semáforos.
- Algoritmos de asignación de memoria: peor hueco y mejor hueco.
- Fragmentación externa y fusión de huecos contiguos.

## Notas

- Los archivos ejecutables, objetos y salidas generadas están incluidos en
  `.gitignore`.
- `particiones.txt` se genera al ejecutar el gestor de memoria.
- Los trozos de `hacha` se crean en el directorio desde el que se ejecuta.
- El repositorio no necesita librerías externas para los programas en C.
