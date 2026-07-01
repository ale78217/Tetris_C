# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Build & Run

Target platform is Linux. Compile with gcc (C99):

```bash
gcc -Wall -Wextra -std=c99 tetris.c -o tetris
./tetris
```

No external libraries — only POSIX headers (`termios.h`, `unistd.h`, `sys/select.h`, `sys/time.h`). Requires `_DEFAULT_SOURCE` for `usleep`.

Remote deploy via plink (from Windows dev machine):

```bash
cat tetris.c | plink -ssh ale@192.168.1.16 -pw ale "cat > ~/tetris.c"
plink -ssh ale@192.168.1.16 -pw ale "gcc -Wall -Wextra -std=c99 ~/tetris.c -o ~/tetris"
```

## Architecture

Single-file C program (`tetris.c`). All functions and state are `static`.

**Sections in order:**
- **Constants & data**: board dimensions, 7 tetromino shapes as 4D array `formas[piece][rotation][row][col]`, ANSI color codes
- **Terminal**: raw mode via `termios`, ANSI escape sequences for cursor/color/clear (no ncurses)
- **Input**: `leerTecla()` uses `select()` + `read()` (not `getchar()`) to capture multi-byte arrow key escape sequences in a single call
- **Logic**: collision detection, line clearing (compact-in-place), NES-style scoring (40/100/300/1200 × level)
- **Drawing**: border, board cells, active piece, ghost/shadow piece (`::` in dark gray), info panel with next piece preview
- **Game loop**: timer-based gravity (`gettimeofday`), speed increases with level (700ms base, -60ms/level, floor 100ms)

## Key constraints

- No Windows APIs — must compile and run on Linux terminal
- No ncurses or third-party dependencies
- Keyboard input must use `read(STDIN_FILENO)` not `getchar()` — stdio buffering breaks multi-byte escape sequence detection with `select()`
- Code and UI strings are in Spanish
