//
// term.c — implementation of the shared raw-terminal input (see term.h).
//
// POSIX (Linux/macOS) and Windows each get their own path behind the same
// four functions. The POSIX side uses termios to switch off canonical
// mode and echo; the Windows side leans on <conio.h>'s _kbhit/_getch,
// which are already unbuffered.
//
// Created by cypheraxis on 2026-07-15.
//

#include <stdio.h>

#include "term.h"

#ifdef _WIN32
    #include <windows.h>
    #include <conio.h>
#else
    #include <unistd.h>
    #include <termios.h>
    #include <fcntl.h>
#endif

/* Whether termGetch() should return immediately (1) or block (0). */
static int g_nonblocking = 0;

#ifndef _WIN32
/* Saved terminal settings so termRawOff() can put things back exactly. */
static struct termios g_saved_termios;
static int g_saved_flags = 0;
static int g_raw_active = 0;
#endif

void termRawOn(int nonblocking) {
    g_nonblocking = nonblocking;
#ifndef _WIN32
    /* Remember the current settings, then clear ICANON (line buffering)
     * and ECHO (printing typed keys). TCSANOW applies it immediately. */
    tcgetattr(STDIN_FILENO, &g_saved_termios);
    struct termios raw = g_saved_termios;
    raw.c_lflag &= ~(unsigned)(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);

    /* For a game loop we also flip stdin into non-blocking mode so a
     * read with no key waiting returns instead of stalling the frame. */
    g_saved_flags = fcntl(STDIN_FILENO, F_GETFL, 0);
    if (nonblocking) {
        fcntl(STDIN_FILENO, F_SETFL, g_saved_flags | O_NONBLOCK);
    }
    g_raw_active = 1;
#endif
}

void termRawOff(void) {
#ifndef _WIN32
    if (!g_raw_active) {
        return;
    }
    tcsetattr(STDIN_FILENO, TCSANOW, &g_saved_termios);
    fcntl(STDIN_FILENO, F_SETFL, g_saved_flags);
    g_raw_active = 0;
#endif
}

int termGetch(void) {
#ifdef _WIN32
    if (g_nonblocking && !_kbhit()) {
        return TERM_NO_KEY;     /* nothing waiting this frame */
    }
    return _getch();            /* blocks in blocking mode     */
#else
    int c = getchar();
    if (c == EOF) {
        /* Two very different things both look like EOF here:
         *   - genuine end of input (piped input closed, Ctrl-D): feof is
         *     set, and the caller should stop — return TERM_EOF.
         *   - non-blocking "no key yet" (read hit EAGAIN): only the error
         *     indicator is set. Clear it so the next frame can read again,
         *     and report "no key" so the loop keeps running. */
        if (feof(stdin)) {
            return TERM_EOF;
        }
        clearerr(stdin);
        return TERM_NO_KEY;
    }
    return c;
#endif
}

void termSleepMs(int ms) {
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    usleep((useconds_t)ms * 1000);
#endif
}

void termHome(void) {
#ifdef _WIN32
    COORD topLeft = {0, 0};
    SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), topLeft);
#else
    fputs("\033[H", stdout);    /* ANSI: move cursor to row 1, col 1 */
#endif
}

void termHideCursor(void) {
#ifdef _WIN32
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_CURSOR_INFO info;
    GetConsoleCursorInfo(h, &info);
    info.bVisible = FALSE;
    SetConsoleCursorInfo(h, &info);
#else
    fputs("\033[?25l", stdout);
#endif
}

void termShowCursor(void) {
#ifdef _WIN32
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_CURSOR_INFO info;
    GetConsoleCursorInfo(h, &info);
    info.bVisible = TRUE;
    SetConsoleCursorInfo(h, &info);
#else
    fputs("\033[?25h", stdout);
#endif
}
