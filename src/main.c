//***************************************************************
// File: main.c
// Description:
//   CLI for the Linux Process Monitor (mini top).
//
//   Behavior:
//   - Takes snapshots of processes from /proc
//   - Computes CPU% using delta ticks between snapshots
//   - Sorts processes by CPU% and prints a table
//   - Refreshes every second (press Ctrl+C to quit)
//
// Notes:
//   - Linux only
//   - CPU% is based on jiffy deltas; it is a reasonable approximation
//***************************************************************

#include "monitor.h"

#include <stdio.h>
#include <string.h>

#define MAX_PROCS 4096
#define TOP_N     20

// Function: print_header
// Parameters:
// unsigned long long total_ticks - current total CPU ticks
// size_t shown - number of processes shown in table
// Output:
// Prints table header
// Notes:
// - Simple formatting similar to "top"
static void print_header(unsigned long long total_ticks, size_t shown) {
    printf("Linux Process Monitor (mini top) | total_ticks=%llu | showing=%zu\n",
           total_ticks, shown);
    printf("--------------------------------------------------------------------------------\n");
    printf("%6s  %-22s  %5s  %10s  %8s\n", "PID", "NAME", "STATE", "RSS(KB)", "CPU(%)");
    printf("--------------------------------------------------------------------------------\n");
}

// Function: print_rows
// Parameters:
// const ProcInfo* arr - process array
// size_t n - number of processes
// size_t top - max rows to print
// Output:
// Prints up to top rows
// Notes:
// - Assumes arr is already sorted
static void print_rows(const ProcInfo *arr, size_t n, size_t top) {
    size_t limit = (n < top) ? n : top;
    for (size_t i = 0; i < limit; i++) {
        printf("%6d  %-22.22s  %5c  %10lu  %8.2f\n",
               arr[i].pid,
               arr[i].name,
               arr[i].state,
               arr[i].rss_kb,
               arr[i].cpu_percent);
    }
}

// Function: main
// Parameters:
// int argc - argument count
// char** argv - argument values (unused currently)
// Output:
// Returns 0 on normal run; non-zero on fatal /proc read failure
// Notes:
// - Press Ctrl+C to exit
int main(int argc, char **argv) {
    (void)argc;
    (void)argv;

    ProcInfo cur[MAX_PROCS];
    ProcPrev prev[MAX_PROCS];

    size_t prev_n = 0;

    unsigned long long total_prev = 0;
    if (!read_total_cpu_ticks(&total_prev)) {
        printf("Error: cannot read /proc/stat. Are you on Linux?\n");
        return 1;
    }

    // Initialize prev table with an initial snapshot
    size_t init_n = read_process_snapshot(cur, MAX_PROCS);
    prev_n = build_prev_table(cur, init_n, prev, MAX_PROCS);

    while (1) {
        sleep_ms(1000);

        unsigned long long total_now = 0;
        if (!read_total_cpu_ticks(&total_now)) {
            printf("Error: cannot read /proc/stat.\n");
            return 1;
        }

        unsigned long long total_delta = (total_now >= total_prev) ? (total_now - total_prev) : 0;
        total_prev = total_now;

        size_t cur_n = read_process_snapshot(cur, MAX_PROCS);

        compute_cpu_percent(cur, cur_n, prev, prev_n, total_delta);
        sort_by_cpu_desc(cur, cur_n);

        clear_screen();
        size_t shown = (cur_n < TOP_N) ? cur_n : TOP_N;
        print_header(total_now, shown);
        print_rows(cur, cur_n, TOP_N);

        // Build prev for next cycle
        prev_n = build_prev_table(cur, cur_n, prev, MAX_PROCS);
    }

    return 0;
}
