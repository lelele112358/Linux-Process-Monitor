//***************************************************************
// File: util.c
// Description:
//   Utility helpers for the Linux Process Monitor project.
//
//   Includes:
//   - ANSI terminal screen clearing
//   - Millisecond sleep helper
//
// Notes:
//   - No /proc logic here (kept separate for cleanliness)
//***************************************************************

#include "monitor.h"

#include <stdio.h>
#include <time.h>

// Function: clear_screen
// Parameters:
// None
// Output:
// Clears the terminal screen and moves cursor to home position
// Notes:
// - Uses ANSI escape sequence "\033[2J\033[H"
void clear_screen(void) {
    printf("\033[2J\033[H");
    fflush(stdout);
}

// Function: sleep_ms
// Parameters:
// int ms - milliseconds to sleep
// Output:
// Sleeps for approximately ms milliseconds
// Notes:
// - Uses nanosleep; may sleep slightly longer due to scheduling
void sleep_ms(int ms) {
    if (ms <= 0) return;

    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}
