//
// term.h — shared raw-terminal input for csoup.
//
// Both tools need to read single keystrokes without the user pressing
// Enter, which the normal (line-buffered) terminal won't do. This module
// wraps the platform-specific "raw mode" plumbing so the engine and the
// map editor can share one keyboard path:
//
//   - engine.c  wants NON-BLOCKING input: poll every frame, keep running
//     even when no key is pressed.
//   - the cursor editor in main.c wants BLOCKING input: sit still until
//     the user presses a key, then act on it.
//
// Both are the same terminal trick with one flag flipped, so they live
// together here. The original hand-rolled version lived inside engine.c
// (linux_kbhit / get_input); this is that idea, generalised and shared.
//
// Created by cypheraxis on 2026-07-15.
//

#ifndef CSOUP_TERM_H
#define CSOUP_TERM_H

/* Non-character return values from termGetch(). Real keys are 0..255, so
 * these negative sentinels can never collide with a keystroke. */
#define TERM_NO_KEY (-1)   /* non-blocking poll: no key waiting this frame */
#define TERM_EOF    (-2)   /* input stream ended (piped input closed/Ctrl-D) */

/* Put the terminal into raw mode (no line buffering, no echo).
 *
 *   nonblocking != 0 -> termGetch() returns immediately, giving -1 when
 *                       no key is waiting (use this for a game loop).
 *   nonblocking == 0 -> termGetch() blocks until a key is pressed
 *                       (use this for a menu-style cursor editor).
 *
 * Always pair with termRawOff() before the program exits so the user's
 * shell is left in a sane state. */
void termRawOn(int nonblocking);

/* Restore the terminal to the state it had before termRawOn(). Safe to
 * call even if raw mode was never enabled. */
void termRawOff(void);

/* Read one keystroke. Returns the character code (0..255), or:
 *   TERM_NO_KEY (-1) — no key is waiting right now (non-blocking mode),
 *   TERM_EOF    (-2) — the input stream has ended; the caller should stop.
 */
int termGetch(void);

/* Sleep for the given number of milliseconds (portable wrapper). */
void termSleepMs(int ms);

/* Move the cursor to the top-left of the terminal without clearing it,
 * so a full-screen redraw overwrites the previous frame in place instead
 * of scrolling (this is what stops the flicker). */
void termHome(void);

/* Hide / show the blinking hardware cursor for a cleaner full-screen UI. */
void termHideCursor(void);
void termShowCursor(void);

#endif /* CSOUP_TERM_H */
