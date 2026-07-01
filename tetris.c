/*
 * TETRIS en ANSI C para terminal Linux
 * Compilar:  gcc tetris.c -o tetris
 * Ejecutar:  ./tetris
 */

#define _DEFAULT_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <termios.h>
#include <sys/select.h>
#include <sys/time.h>

#define ANCHO        10
#define ALTO         20
#define NUM_PIEZAS   7
#define NUM_ROT      4
#define DIM          4

static const char *colores[NUM_PIEZAS] = {
    "\033[96m",  /* I - cian    */
    "\033[93m",  /* O - amarillo */
    "\033[95m",  /* T - magenta  */
    "\033[92m",  /* S - verde    */
    "\033[91m",  /* Z - rojo     */
    "\033[94m",  /* J - azul     */
    "\033[33m"   /* L - naranja  */
};

#define RESET "\033[0m"

static const int formas[NUM_PIEZAS][NUM_ROT][DIM][DIM] = {
/* I */
{
    {{0,0,0,0},{1,1,1,1},{0,0,0,0},{0,0,0,0}},
    {{0,0,1,0},{0,0,1,0},{0,0,1,0},{0,0,1,0}},
    {{0,0,0,0},{0,0,0,0},{1,1,1,1},{0,0,0,0}},
    {{0,1,0,0},{0,1,0,0},{0,1,0,0},{0,1,0,0}}
},
/* O */
{
    {{0,1,1,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}},
    {{0,1,1,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}},
    {{0,1,1,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}},
    {{0,1,1,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}}
},
/* T */
{
    {{0,1,0,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}},
    {{0,1,0,0},{0,1,1,0},{0,1,0,0},{0,0,0,0}},
    {{0,0,0,0},{1,1,1,0},{0,1,0,0},{0,0,0,0}},
    {{0,1,0,0},{1,1,0,0},{0,1,0,0},{0,0,0,0}}
},
/* S */
{
    {{0,1,1,0},{1,1,0,0},{0,0,0,0},{0,0,0,0}},
    {{0,1,0,0},{0,1,1,0},{0,0,1,0},{0,0,0,0}},
    {{0,0,0,0},{0,1,1,0},{1,1,0,0},{0,0,0,0}},
    {{1,0,0,0},{1,1,0,0},{0,1,0,0},{0,0,0,0}}
},
/* Z */
{
    {{1,1,0,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}},
    {{0,0,1,0},{0,1,1,0},{0,1,0,0},{0,0,0,0}},
    {{0,0,0,0},{1,1,0,0},{0,1,1,0},{0,0,0,0}},
    {{0,1,0,0},{1,1,0,0},{1,0,0,0},{0,0,0,0}}
},
/* J */
{
    {{1,0,0,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}},
    {{0,1,1,0},{0,1,0,0},{0,1,0,0},{0,0,0,0}},
    {{0,0,0,0},{1,1,1,0},{0,0,1,0},{0,0,0,0}},
    {{0,1,0,0},{0,1,0,0},{1,1,0,0},{0,0,0,0}}
},
/* L */
{
    {{0,0,1,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}},
    {{0,1,0,0},{0,1,0,0},{0,1,1,0},{0,0,0,0}},
    {{0,0,0,0},{1,1,1,0},{1,0,0,0},{0,0,0,0}},
    {{1,1,0,0},{0,1,0,0},{0,1,0,0},{0,0,0,0}}
}
};

static int tablero[ALTO][ANCHO];

typedef struct {
    int tipo, rot, x, y;
} Pieza;

static Pieza actual, siguiente;
static int puntuacion, lineasTot, nivel;
static int fin;
static struct termios orig;

/* ---------- Terminal ---------- */

static void termRaw(void) {
    struct termios t;
    tcgetattr(STDIN_FILENO, &orig);
    t = orig;
    t.c_lflag &= ~(ICANON | ECHO);
    t.c_cc[VMIN] = 0;
    t.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &t);
}

static void termRestore(void) {
    tcsetattr(STDIN_FILENO, TCSANOW, &orig);
}

static void cursor(int x, int y) {
    printf("\033[%d;%dH", y + 1, x + 1);
}

static void limpiarPantalla(void) {
    printf("\033[2J");
}

static void ocultarCursor(void) {
    printf("\033[?25l");
}

static void mostrarCursor(void) {
    printf("\033[?25h");
}

#define KEY_NONE  -1
#define KEY_UP    256
#define KEY_DOWN  257
#define KEY_RIGHT 258
#define KEY_LEFT  259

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
            switch (buf[2]) {
                case 'A': return KEY_UP;
                case 'B': return KEY_DOWN;
                case 'C': return KEY_RIGHT;
                case 'D': return KEY_LEFT;
            }
        }
        if (n == 1) return 27;
        return KEY_NONE;
    }

    return buf[0];
}

static long msActual(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000L + tv.tv_usec / 1000L;
}

/* ---------- Logica ---------- */

static int colision(int tipo, int rot, int px, int py) {
    int f, c;
    for (f = 0; f < DIM; f++) {
        for (c = 0; c < DIM; c++) {
            if (formas[tipo][rot][f][c]) {
                int tx = px + c;
                int ty = py + f;
                if (tx < 0 || tx >= ANCHO || ty >= ALTO)
                    return 1;
                if (ty >= 0 && tablero[ty][tx])
                    return 1;
            }
        }
    }
    return 0;
}

static void genPieza(Pieza *p) {
    p->tipo = rand() % NUM_PIEZAS;
    p->rot = 0;
    p->x = ANCHO / 2 - 2;
    p->y = -1;
}

static void fijar(void) {
    int f, c;
    for (f = 0; f < DIM; f++)
        for (c = 0; c < DIM; c++)
            if (formas[actual.tipo][actual.rot][f][c]) {
                int tx = actual.x + c;
                int ty = actual.y + f;
                if (ty >= 0 && ty < ALTO && tx >= 0 && tx < ANCHO)
                    tablero[ty][tx] = actual.tipo + 1;
            }
}

static int limpiarLineas(void) {
    int f, c, dest, n = 0;
    for (f = ALTO - 1, dest = ALTO - 1; f >= 0; f--) {
        int llena = 1;
        for (c = 0; c < ANCHO; c++)
            if (!tablero[f][c]) { llena = 0; break; }
        if (!llena) {
            if (dest != f)
                for (c = 0; c < ANCHO; c++)
                    tablero[dest][c] = tablero[f][c];
            dest--;
        } else {
            n++;
        }
    }
    for (f = dest; f >= 0; f--)
        for (c = 0; c < ANCHO; c++)
            tablero[f][c] = 0;
    return n;
}

static void sumarPuntos(int n) {
    static const int t[5] = {0, 40, 100, 300, 1200};
    if (n > 0) {
        puntuacion += t[n] * nivel;
        lineasTot += n;
        nivel = 1 + lineasTot / 10;
    }
}

static int spawnPieza(void) {
    actual = siguiente;
    genPieza(&siguiente);
    return colision(actual.tipo, actual.rot, actual.x, actual.y);
}

/* ---------- Dibujo ---------- */

static void dibujarCelda(int x, int y, int val) {
    cursor(x * 2 + 1, y + 1);
    if (val)
        printf("%s[]%s", colores[val - 1], RESET);
    else
        printf("  ");
}

static void dibujarBorde(void) {
    int i;
    printf(RESET);
    cursor(0, 0);
    printf("+");
    for (i = 0; i < ANCHO * 2; i++) printf("-");
    printf("+");

    for (i = 0; i < ALTO; i++) {
        cursor(0, i + 1);
        printf("|");
        cursor(ANCHO * 2 + 1, i + 1);
        printf("|");
    }

    cursor(0, ALTO + 1);
    printf("+");
    for (i = 0; i < ANCHO * 2; i++) printf("-");
    printf("+");
}

static void dibujarTablero(void) {
    int f, c;
    for (f = 0; f < ALTO; f++)
        for (c = 0; c < ANCHO; c++)
            dibujarCelda(c, f, tablero[f][c]);
}

static void dibujarPieza(const Pieza *p, int borrar) {
    int f, c;
    for (f = 0; f < DIM; f++)
        for (c = 0; c < DIM; c++)
            if (formas[p->tipo][p->rot][f][c]) {
                int tx = p->x + c;
                int ty = p->y + f;
                if (ty >= 0 && ty < ALTO && tx >= 0 && tx < ANCHO)
                    dibujarCelda(tx, ty, borrar ? tablero[ty][tx] : p->tipo + 1);
            }
}

static void dibujarSombra(void) {
    Pieza s = actual;
    int f, c;
    while (!colision(s.tipo, s.rot, s.x, s.y + 1))
        s.y++;
    for (f = 0; f < DIM; f++)
        for (c = 0; c < DIM; c++)
            if (formas[s.tipo][s.rot][f][c]) {
                int tx = s.x + c;
                int ty = s.y + f;
                if (ty >= 0 && ty < ALTO && tx >= 0 && tx < ANCHO && !tablero[ty][tx]) {
                    cursor(tx * 2 + 1, ty + 1);
                    printf("\033[90m::%s", RESET);
                }
            }
}

static void borrarSombra(void) {
    Pieza s = actual;
    int f, c;
    while (!colision(s.tipo, s.rot, s.x, s.y + 1))
        s.y++;
    for (f = 0; f < DIM; f++)
        for (c = 0; c < DIM; c++)
            if (formas[s.tipo][s.rot][f][c]) {
                int tx = s.x + c;
                int ty = s.y + f;
                if (ty >= 0 && ty < ALTO && tx >= 0 && tx < ANCHO && !tablero[ty][tx])
                    dibujarCelda(tx, ty, 0);
            }
}

static void dibujarPanel(void) {
    int px = ANCHO * 2 + 4, f, c;
    printf(RESET);

    cursor(px, 1);  printf("PUNTOS: %-8d", puntuacion);
    cursor(px, 2);  printf("LINEAS: %-4d", lineasTot);
    cursor(px, 3);  printf("NIVEL:  %-4d", nivel);

    cursor(px, 5);  printf("SIGUIENTE:");
    for (f = 0; f < 4; f++) {
        cursor(px, 6 + f);
        printf("        ");
        for (c = 0; c < 4; c++)
            if (formas[siguiente.tipo][0][f][c]) {
                cursor(px + c * 2, 6 + f);
                printf("%s[]%s", colores[siguiente.tipo], RESET);
            }
    }

    cursor(px, 12); printf("Controles:");
    cursor(px, 13); printf(" \xe2\x86\x90\xe2\x86\x91\xe2\x86\x92  mover/rotar");
    cursor(px, 14); printf(" \xe2\x86\x93      bajar");
    cursor(px, 15); printf(" espacio caida");
    cursor(px, 16); printf(" q       salir");
}

/* ---------- Acciones ---------- */

static void mover(int dx) {
    if (!colision(actual.tipo, actual.rot, actual.x + dx, actual.y)) {
        borrarSombra();
        dibujarPieza(&actual, 1);
        actual.x += dx;
        dibujarSombra();
        dibujarPieza(&actual, 0);
    }
}

static void rotar(void) {
    int nr = (actual.rot + 1) % NUM_ROT;
    if (!colision(actual.tipo, nr, actual.x, actual.y)) {
        borrarSombra();
        dibujarPieza(&actual, 1);
        actual.rot = nr;
        dibujarSombra();
        dibujarPieza(&actual, 0);
    }
}

static int bajar(int pts) {
    if (!colision(actual.tipo, actual.rot, actual.x, actual.y + 1)) {
        dibujarPieza(&actual, 1);
        actual.y++;
        dibujarPieza(&actual, 0);
        puntuacion += pts;
        return 0;
    }
    return 1;
}

static void caida(void) {
    borrarSombra();
    while (!bajar(2))
        ;
}

static void cicloFijar(void) {
    fijar();
    sumarPuntos(limpiarLineas());
    if (spawnPieza()) fin = 1;
    dibujarTablero();
    dibujarSombra();
    dibujarPieza(&actual, 0);
    dibujarPanel();
}

/* ---------- Main ---------- */

int main(void) {
    long ult;
    int vel;

    srand((unsigned)time(NULL));
    termRaw();
    limpiarPantalla();
    ocultarCursor();

    memset(tablero, 0, sizeof(tablero));
    puntuacion = lineasTot = 0;
    nivel = 1;
    fin = 0;

    genPieza(&siguiente);
    spawnPieza();

    dibujarBorde();
    dibujarTablero();
    dibujarSombra();
    dibujarPieza(&actual, 0);
    dibujarPanel();
    fflush(stdout);

    ult = msActual();

    while (!fin) {
        vel = 700 - (nivel - 1) * 60;
        if (vel < 100) vel = 100;

        {
            int tecla = leerTecla();
            switch (tecla) {
                case KEY_UP:    rotar();    break;
                case KEY_DOWN:
                    if (bajar(1)) cicloFijar();
                    dibujarPanel();
                    break;
                case KEY_RIGHT: mover(1);   break;
                case KEY_LEFT:  mover(-1);  break;
                case ' ':
                    caida();
                    cicloFijar();
                    break;
                case 'q': case 'Q': case 27:
                    fin = 1;
                    break;
                default:
                    break;
            }
        }

        if (msActual() - ult >= vel) {
            if (bajar(0)) cicloFijar();
            dibujarPanel();
            ult = msActual();
        }

        fflush(stdout);
        usleep(15000);
    }

    mostrarCursor();
    termRestore();
    cursor(0, ALTO + 3);
    printf("\033[91mGAME OVER\033[0m - Puntuacion: %d\n\n", puntuacion);

    return 0;
}
