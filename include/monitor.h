//***************************************************************
// File: monitor.h
// Description:
//   Public interface for the Linux Process Monitor (mini top).
//
//   Provides data structures and function declarations for:
//   - Reading process info from /proc
//   - Computing per-process CPU% using deltas over time
//   - Sorting and displaying process tables
//
// Notes:
//   - Linux only (requires /proc filesystem)
//   - Designed for small to medium process counts
//***************************************************************

#ifndef MONITOR_H
#define MONITOR_H

#include <stddef.h>

#define MAX_NAME_LEN 64

typedef struct {
    int pid;
    char name[MAX_NAME_LEN];
    char state;                 // e.g., R,S,D,Z,T,...
    unsigned long rss_kb;        // resident set size in KB

    unsigned long long cpu_ticks; // utime+stime from /proc/[pid]/stat

    // CPU% computed from delta ticks / delta total system ticks
    double cpu_percent;
} ProcInfo;

typedef struct {
    int pid;
    unsigned long long last_cpu_ticks;
} ProcPrev;

// Function: read_total_cpu_ticks
// Parameters:
// unsigned long long* out_total - total CPU ticks (all cores) from /proc/stat
// Output:
// Returns 1 on success, 0 on failure
// Notes:
// - Uses the first "cpu " line in /proc/stat
int read_total_cpu_ticks(unsigned long long *out_total);

// Function: read_process_snapshot
// Parameters:
// ProcInfo* out - output array of ProcInfo
// size_t cap - capacity of output array
// Output:
// Returns number of processes written to out (<= cap)
// Notes:
// - Reads /proc/[pid]/stat and /proc/[pid]/status
size_t read_process_snapshot(ProcInfo *out, size_t cap);

// Function: compute_cpu_percent
// Parameters:
// ProcInfo* cur - current snapshot array (will be updated with cpu_percent)
// size_t cur_n - number of elements in cur
// const ProcPrev* prev - previous tick array
// size_t prev_n - number of elements in prev
// unsigned long long total_delta - delta of total CPU ticks between snapshots
// Output:
// Updates cur[i].cpu_percent for each process
// Notes:
// - CPU% = 100 * (proc_delta / total_delta)
// - If total_delta is 0, CPU% becomes 0
void compute_cpu_percent(ProcInfo *cur, size_t cur_n,
                         const ProcPrev *prev, size_t prev_n,
                         unsigned long long total_delta);

// Function: build_prev_table
// Parameters:
// const ProcInfo* cur - current snapshot array
// size_t cur_n - number of elements in cur
// ProcPrev* out_prev - output previous table
// size_t cap - capacity of out_prev
// Output:
// Returns number of entries written to out_prev
// Notes:
// - Stores pid + cpu_ticks for next iteration
size_t build_prev_table(const ProcInfo *cur, size_t cur_n, ProcPrev *out_prev, size_t cap);

// Function: sort_by_cpu_desc
// Parameters:
// ProcInfo* arr - process array to sort
// size_t n - number of elements
// Output:
// Sorts array in-place (descending by cpu_percent)
// Notes:
// - Tie-breaker: higher RSS first
void sort_by_cpu_desc(ProcInfo *arr, size_t n);

// Function: clear_screen
// Parameters:
// None
// Output:
// Clears terminal screen using ANSI escape codes
// Notes:
// - Works on most terminals
void clear_screen(void);

// Function: sleep_ms
// Parameters:
// int ms - milliseconds to sleep
// Output:
// Sleeps for approx ms milliseconds
// Notes:
// - Uses nanosleep
void sleep_ms(int ms);

#endif
