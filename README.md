# Tetris en ANSI C para Terminal Linux

Implementacion completa del clasico juego Tetris en un unico archivo de C, sin dependencias externas. Funciona en cualquier terminal Linux con soporte de secuencias de escape ANSI.

![Lenguaje](https://img.shields.io/badge/Lenguaje-C99-blue)
![Plataforma](https://img.shields.io/badge/Plataforma-Linux-green)
![Licencia](https://img.shields.io/badge/Licencia-MIT-yellow)

---

## Tabla de contenidos

- [Requisitos](#requisitos)
- [Compilacion y ejecucion](#compilacion-y-ejecucion)
- [Controles](#controles)
- [Arquitectura del codigo](#arquitectura-del-codigo)
  - [Constantes y definiciones](#1-constantes-y-definiciones)
  - [Representacion de piezas](#2-representacion-de-piezas)
  - [El tablero](#3-el-tablero)
  - [Manejo del terminal](#4-manejo-del-terminal)
  - [Lectura de teclado](#5-lectura-de-teclado)
  - [Logica del juego](#6-logica-del-juego)
  - [Sistema de dibujo](#7-sistema-de-dibujo)
  - [Bucle principal](#8-bucle-principal)
- [Sistema de puntuacion](#sistema-de-puntuacion)
- [Diagrama de flujo del juego](#diagrama-de-flujo-del-juego)

---

## Requisitos

- Sistema operativo Linux (o cualquier POSIX compatible)
- Compilador GCC
- Terminal con soporte de secuencias de escape ANSI (practicamente todos los terminales modernos)
- Terminal de al menos 50 columnas x 24 filas

No se requiere ninguna biblioteca externa. El programa utiliza exclusivamente:

| Cabecera          | Uso                                              |
|-------------------|--------------------------------------------------|
| `stdio.h`         | Entrada/salida estandar (`printf`, `read`)        |
| `stdlib.h`        | Funciones generales (`rand`, `srand`)             |
| `string.h`        | Manejo de memoria (`memset`)                      |
| `time.h`          | Semilla aleatoria (`time`)                        |
| `unistd.h`        | Llamadas POSIX (`read`, `usleep`, `STDIN_FILENO`) |
| `termios.h`       | Configuracion del terminal (modo raw)             |
| `sys/select.h`    | Deteccion de entrada disponible (`select`)        |
| `sys/time.h`      | Medicion de tiempo (`gettimeofday`)               |

---

## Compilacion y ejecucion

```bash
gcc -Wall -Wextra -std=c99 tetris.c -o tetris
./tetris
```

La macro `_DEFAULT_SOURCE` se define al inicio del archivo para que `usleep()` quede disponible bajo el estandar C99.

---

## Controles

| Tecla          | Accion                                    |
|----------------|-------------------------------------------|
| Flecha arriba  | Rotar la pieza 90 grados en sentido horario |
| Flecha abajo   | Bajar la pieza una posicion (soft drop)   |
| Flecha izquierda | Mover la pieza a la izquierda           |
| Flecha derecha | Mover la pieza a la derecha               |
| Espacio        | Caida instantanea (hard drop)             |
| Q / ESC        | Salir del juego                           |

---

## Arquitectura del codigo

El programa esta contenido en un unico archivo `tetris.c` organizado en secciones logicas. A continuacion se explica cada una en detalle.

### 1. Constantes y definiciones

```c
#define ANCHO        10    /* columnas del tablero */
#define ALTO         20    /* filas del tablero    */
#define NUM_PIEZAS   7     /* tipos de tetromino   */
#define NUM_ROT      4     /* rotaciones por pieza */
#define DIM          4     /* dimension de la matriz de cada pieza (4x4) */
```

- **ANCHO y ALTO**: dimensiones del campo de juego, siguiendo el estandar clasico de Tetris (10 columnas x 20 filas).
- **NUM_PIEZAS**: las 7 piezas estandar del Tetris (I, O, T, S, Z, J, L).
- **NUM_ROT**: cada pieza tiene 4 estados de rotacion (0, 90, 180 y 270 grados).
- **DIM**: cada pieza se almacena dentro de una cuadricula de 4x4 celdas.

Los colores se definen como cadenas de secuencias de escape ANSI:

```c
static const char *colores[NUM_PIEZAS] = {
    "\033[96m",  /* I - cian claro  */
    "\033[93m",  /* O - amarillo    */
    "\033[95m",  /* T - magenta     */
    "\033[92m",  /* S - verde       */
    "\033[91m",  /* Z - rojo        */
    "\033[94m",  /* J - azul        */
    "\033[33m"   /* L - naranja     */
};
```

El formato `\033[XXm` es un codigo de escape ANSI donde `XX` es el numero de color. `\033[0m` (macro `RESET`) restablece el color por defecto del terminal.

### 2. Representacion de piezas

Las 7 piezas del Tetris se almacenan en un arreglo de 4 dimensiones:

```c
static const int formas[NUM_PIEZAS][NUM_ROT][DIM][DIM];
```

Las dimensiones significan:
- **Dimension 1** (`NUM_PIEZAS = 7`): tipo de pieza (I, O, T, S, Z, J, L)
- **Dimension 2** (`NUM_ROT = 4`): estado de rotacion (0°, 90°, 180°, 270°)
- **Dimension 3** (`DIM = 4`): fila dentro de la cuadricula 4x4
- **Dimension 4** (`DIM = 4`): columna dentro de la cuadricula 4x4

Un valor `1` indica que esa celda esta ocupada por la pieza, `0` que esta vacia.

Por ejemplo, la pieza T en su rotacion 0 se ve asi:

```
0 1 0 0       . X . .
1 1 1 0  -->  X X X .
0 0 0 0       . . . .
0 0 0 0       . . . .
```

La pieza O (cuadrado) tiene las 4 rotaciones identicas porque rotar un cuadrado no cambia su forma.

### 3. El tablero

```c
static int tablero[ALTO][ANCHO];
```

El tablero es una matriz bidimensional de `20 x 10` enteros:
- **Valor 0**: celda vacia
- **Valores 1 a 7**: celda ocupada por una pieza fija (el valor indica el tipo de pieza para determinar su color al dibujar)

La fila 0 es la parte superior y la fila 19 es la inferior.

La pieza activa NO se almacena en el tablero mientras se mueve. Solo se "fija" en el tablero cuando aterriza. Esto simplifica la deteccion de colisiones y el dibujado.

La estructura `Pieza` representa una pieza en movimiento:

```c
typedef struct {
    int tipo;  /* indice en formas[] (0-6)          */
    int rot;   /* rotacion actual (0-3)              */
    int x, y;  /* posicion en el tablero (esquina superior izquierda de la cuadricula 4x4) */
} Pieza;
```

Se mantienen dos piezas globales:
- `actual`: la pieza que el jugador esta controlando
- `siguiente`: la proxima pieza que aparecera (se muestra en el panel lateral)

### 4. Manejo del terminal

#### Modo raw

Por defecto, un terminal Linux trabaja en **modo canonico**: la entrada se procesa linea por linea y se hace echo de las teclas. Esto no sirve para un juego donde necesitamos leer teclas individuales sin esperar Enter.

```c
static void termRaw(void) {
    struct termios t;
    tcgetattr(STDIN_FILENO, &orig);  /* guardar configuracion original */
    t = orig;
    t.c_lflag &= ~(ICANON | ECHO);  /* desactivar modo canonico y echo */
    t.c_cc[VMIN] = 0;               /* read() no espera bytes minimos  */
    t.c_cc[VTIME] = 0;              /* read() no espera tiempo minimo  */
    tcsetattr(STDIN_FILENO, TCSANOW, &t);
}
```

- `ICANON`: desactivado para que `read()` devuelva caracteres inmediatamente sin esperar salto de linea.
- `ECHO`: desactivado para que las teclas presionadas no aparezcan en pantalla.
- `VMIN = 0, VTIME = 0`: `read()` se vuelve no-bloqueante, devuelve 0 si no hay datos disponibles.

La configuracion original se guarda en `orig` y se restaura al terminar el juego con `termRestore()`.

#### Secuencias de escape ANSI

Todo el dibujado en pantalla se realiza con secuencias de escape ANSI, evitando la necesidad de bibliotecas como ncurses:

| Secuencia      | Funcion                        |
|----------------|--------------------------------|
| `\033[2J`      | Limpiar toda la pantalla       |
| `\033[y;xH`    | Mover cursor a la posicion x,y |
| `\033[?25l`    | Ocultar cursor                 |
| `\033[?25h`    | Mostrar cursor                 |
| `\033[XXm`     | Establecer color de texto      |
| `\033[0m`      | Restablecer color por defecto  |

La funcion `cursor(x, y)` posiciona el cursor en una coordenada de pantalla. Esto permite redibujar celdas individuales sin repintar toda la pantalla.

### 5. Lectura de teclado

Esta es una de las partes mas delicadas del programa. Las teclas de flecha en un terminal Linux generan secuencias de 3 bytes:

| Tecla    | Bytes que genera        |
|----------|-------------------------|
| Arriba   | `ESC` (27), `[`, `A`   |
| Abajo    | `ESC` (27), `[`, `B`   |
| Derecha  | `ESC` (27), `[`, `C`   |
| Izquierda| `ESC` (27), `[`, `D`   |

El desafio es distinguir una tecla de flecha (secuencia de 3 bytes) de la tecla ESC sola (1 byte).

**Solucion implementada**: la funcion `leerTecla()` usa `select()` para verificar si hay datos disponibles y despues `read()` para leer todos los bytes de golpe:

```c
static int leerTecla(void) {
    unsigned char buf[8];
    int n;
    struct timeval tv = {0, 0};
    fd_set fds;

    FD_ZERO(&fds);
    FD_SET(STDIN_FILENO, &fds);
    if (select(STDIN_FILENO + 1, &fds, NULL, NULL, &tv) <= 0)
        return KEY_NONE;

    n = read(STDIN_FILENO, buf, sizeof(buf));
    if (n <= 0) return KEY_NONE;

    if (buf[0] == 27) {
        if (n >= 3 && buf[1] == '[') {
            switch (buf[2]) { /* decodificar flecha */ }
        }
        if (n == 1) return 27; /* ESC solo */
        return KEY_NONE;
    }
    return buf[0]; /* tecla normal */
}
```

**Por que `read()` y no `getchar()`**: la funcion `getchar()` de stdio usa un buffer interno en espacio de usuario. Cuando llega una secuencia de 3 bytes, `getchar()` puede leer los 3 al buffer de stdio de golpe. Despues, `select()` (que opera sobre el file descriptor del kernel) reporta que no hay mas datos, porque ya fueron consumidos al buffer de stdio. Esto causa que el programa interprete cada flecha como ESC sola y termine. Usando `read()` directamente sobre `STDIN_FILENO`, los bytes se leen sin buffering intermedio y `select()` refleja correctamente el estado real.

### 6. Logica del juego

#### Deteccion de colisiones

```c
static int colision(int tipo, int rot, int px, int py);
```

Verifica si una pieza con un tipo, rotacion y posicion dados colisiona con algo. Recorre las 16 celdas (4x4) de la pieza y para cada celda ocupada (`formas[tipo][rot][f][c] == 1`) verifica:

1. **Limite izquierdo**: `px + c < 0`
2. **Limite derecho**: `px + c >= ANCHO`
3. **Limite inferior**: `py + f >= ALTO`
4. **Pieza fija en el tablero**: `tablero[py + f][px + c] != 0`

No se verifica el limite superior (`py + f < 0`) como colision para permitir que las piezas comiencen parcialmente fuera de la pantalla (aparecen desde arriba).

Esta funcion se usa antes de cada movimiento, rotacion o caida para determinar si la accion es valida.

#### Generacion de piezas

```c
static void genPieza(Pieza *p);
```

Crea una pieza nueva con tipo aleatorio (`rand() % 7`), rotacion 0, posicion horizontal centrada (`ANCHO / 2 - 2 = 3`) y posicion vertical -1 (una fila por encima del tablero visible, para que la pieza "entre" desde arriba).

El sistema usa dos piezas: `actual` (en juego) y `siguiente` (mostrada en el panel). Cuando la pieza actual aterriza, `siguiente` pasa a ser `actual` y se genera una nueva `siguiente`. Si la nueva `actual` colisiona inmediatamente al aparecer, el juego termina.

#### Fijar pieza

```c
static void fijar(void);
```

Cuando una pieza ya no puede bajar mas, se "fija" en el tablero: los valores de sus celdas se copian al arreglo `tablero[][]` con el valor `tipo + 1` (valores 1-7, reservando 0 para vacio).

#### Limpieza de lineas

```c
static int limpiarLineas(void);
```

Recorre el tablero de abajo hacia arriba usando un algoritmo de compactacion in-place con dos punteros:

- **Puntero de lectura** (`f`): examina cada fila
- **Puntero de escritura** (`dest`): indica donde copiar la siguiente fila no completa

Funcionamiento:
1. Si la fila NO esta completa, se copia a la posicion `dest` y `dest` retrocede una fila
2. Si la fila SI esta completa, se ignora (no se copia) y se incrementa el contador
3. Al final, las filas superiores restantes (de `dest` hacia arriba) se rellenan con ceros

Este algoritmo es eficiente porque realiza la eliminacion y compactacion en una sola pasada, sin necesidad de arreglos auxiliares.

#### Ciclo de fijacion

```c
static void cicloFijar(void);
```

Ejecuta la secuencia completa cuando una pieza aterriza:
1. Fijar la pieza en el tablero
2. Limpiar lineas completas y sumar puntos
3. Generar la siguiente pieza (verificar game over)
4. Redibujar tablero, sombra, pieza y panel

### 7. Sistema de dibujo

Cada celda del tablero ocupa **2 caracteres** de ancho en pantalla (`[]` para ocupada, `  ` para vacia). Esto mantiene una proporcion mas cuadrada ya que los caracteres del terminal son mas altos que anchos.

#### Celdas

```c
static void dibujarCelda(int x, int y, int val);
```

Posiciona el cursor en `(x*2 + 1, y + 1)` (el +1 es por el borde) y dibuja:
- Si `val > 0`: `[]` con el color ANSI correspondiente al tipo de pieza
- Si `val == 0`: dos espacios en blanco

#### Borde

```c
static void dibujarBorde(void);
```

Dibuja un marco alrededor del tablero usando caracteres ASCII:
```
+--------------------+
|                    |
|                    |
|    (area de juego) |
|                    |
+--------------------+
```

#### Pieza activa

```c
static void dibujarPieza(const Pieza *p, int borrar);
```

Dibuja o borra la pieza activa. El parametro `borrar`:
- **0**: dibuja la pieza con su color
- **1**: "borra" la pieza redibujando las celdas del tablero que habia debajo (restaurando el fondo)

Este patron de borrar-mover-dibujar es esencial para el movimiento sin parpadeo.

#### Sombra (ghost piece)

```c
static void dibujarSombra(void);
static void borrarSombra(void);
```

La sombra muestra donde caera la pieza si se deja caer. Se calcula tomando la posicion actual y bajandola hasta que colisione. Se dibuja con el caracter `::` en gris oscuro (`\033[90m`), solo en celdas que no estan ocupadas por piezas fijas en el tablero.

#### Panel informativo

```c
static void dibujarPanel(void);
```

Se dibuja a la derecha del tablero (a partir de la columna `ANCHO * 2 + 4`) y muestra:
- Puntuacion actual
- Total de lineas eliminadas
- Nivel actual
- Vista previa de la siguiente pieza
- Controles del juego

### 8. Bucle principal

El bucle del juego (`while (!fin)`) realiza tres operaciones en cada iteracion:

#### a) Leer entrada

Se llama a `leerTecla()` una vez por ciclo. Segun la tecla:
- **Flechas**: mover, rotar o bajar la pieza
- **Espacio**: caida instantanea (hard drop) — baja la pieza hasta que colisione y la fija
- **Q / ESC**: terminar el juego

#### b) Gravedad automatica

Cada cierto intervalo de tiempo, la pieza baja automaticamente una posicion:

```c
if (msActual() - ult >= vel) {
    if (bajar(0)) cicloFijar();
    ult = msActual();
}
```

La velocidad se calcula como:
```c
vel = 700 - (nivel - 1) * 60;
if (vel < 100) vel = 100;
```

| Nivel | Velocidad (ms) | Descripcion          |
|-------|----------------|----------------------|
| 1     | 700            | Velocidad inicial    |
| 2     | 640            | Un poco mas rapido   |
| 3     | 580            | Ritmo moderado       |
| 5     | 460            | Ritmo medio-alto     |
| 8     | 280            | Rapido               |
| 10    | 160            | Muy rapido           |
| 11+   | 100            | Velocidad maxima     |

#### c) Refresco

Despues de procesar entrada y gravedad:
```c
fflush(stdout);   /* enviar todo lo pendiente al terminal */
usleep(15000);    /* esperar 15ms (~66 FPS maximo)        */
```

El `usleep(15000)` evita que el bucle consuma el 100% de la CPU. Con 15ms de pausa, el juego corre a un maximo de ~66 cuadros por segundo, suficiente para un juego de este tipo.

---

## Sistema de puntuacion

El sistema de puntuacion sigue el esquema clasico del Tetris de NES:

```c
static const int t[5] = {0, 40, 100, 300, 1200};
puntuacion += t[lineas_eliminadas] * nivel;
```

| Lineas eliminadas | Puntos base | Nivel 1 | Nivel 5 | Nivel 10 |
|-------------------|-------------|---------|---------|----------|
| 1 (Single)        | 40          | 40      | 200     | 400      |
| 2 (Double)        | 100         | 100     | 500     | 1000     |
| 3 (Triple)        | 300         | 300     | 1500    | 3000     |
| 4 (Tetris)        | 1200        | 1200    | 6000    | 12000    |

El nivel avanza cada 10 lineas eliminadas: `nivel = 1 + lineasTot / 10`.

Puntos adicionales por bajar manualmente:
- **Soft drop** (flecha abajo): 1 punto por cada celda que baja
- **Hard drop** (espacio): 2 puntos por cada celda que baja

---

## Diagrama de flujo del juego

```
              INICIO
                |
        Inicializar terminal
        (modo raw, limpiar pantalla)
                |
        Generar primera pieza
                |
        Dibujar tablero inicial
                |
     +--------->|
     |    Leer teclado
     |          |
     |    +-----+------+-------+-------+
     |    |     |      |       |       |
     |   Izq   Der   Rotar   Abajo  Espacio
     |    |     |      |       |       |
     |    +-----+------+       |    Caida
     |          |              |   instantanea
     |     Mover si no         |       |
     |     hay colision        |       |
     |          |         Bajar 1      |
     |          |          posicion    |
     |          |              |       |
     |          |         Colision?    |
     |          |          /     \     |
     |          |        No      Si---+
     |          |         |           |
     |          |         |      Fijar pieza
     |          |         |           |
     |          |         |      Limpiar lineas
     |          |         |      completas
     |          |         |           |
     |          |         |      Sumar puntos
     |          |         |           |
     |          |         |      Nueva pieza
     |          |         |           |
     |          |         |      Colision
     |          |         |      inmediata?
     |          |         |       /     \
     |          |         |     No    Si --> GAME OVER
     |          |         |      |
     |    Gravedad automatica    |
     |    (temporizador)         |
     |          |                |
     |    Redibujar pantalla     |
     |          |                |
     +----------+----------------+
```

---

## Estructura de archivos

```
Tetris_C/
  tetris.c       - Codigo fuente completo del juego
  CLAUDE.md      - Guia para Claude Code
  .gitignore     - Archivos excluidos del repositorio
  README.md      - Esta documentacion
```
