//***************************************************************
// File: procfs.c
// Description:
//   Implements /proc filesystem parsing for the Linux Process Monitor.
//
//   Reads:
//   - Total CPU ticks from /proc/stat
//   - Per-process name/state/cpu ticks from /proc/[pid]/stat
//   - RSS from /proc/[pid]/status (VmRSS)
//
// Notes:
//   - Linux only
//   - Parsing is intentionally conservative and avoids fancy dependencies
//***************************************************************

#include "monitor.h"

#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <ctype.h>
#include <stdlib.h>

// Function: is_all_digits
// Parameters:
// const char* s - string to test
// Output:
// Returns 1 if s contains only digits and is non-empty, else 0
// Notes:
// - Used to detect numeric /proc directory names (PIDs)
static int is_all_digits(const char *s) {
    if (!s || !*s) return 0;
    for (; *s; s++) {
        if (!isdigit((unsigned char)*s)) return 0;
    }
    return 1;
}

// Function: read_total_cpu_ticks
// Parameters:
// unsigned long long* out_total - total CPU ticks from /proc/stat
// Output:
// Returns 1 on success, 0 on failure
// Notes:
// - Sums user,nice,system,idle,iowait,irq,softirq,steal,guest,guest_nice
int read_total_cpu_ticks(unsigned long long *out_total) {
    if (!out_total) return 0;

    FILE *f = fopen("/proc/stat", "r");
    if (!f) return 0;

    // cpu  user nice system idle iowait irq softirq steal guest guest_nice
    char label[16];
    unsigned long long v[10] = {0};

    int ok = fscanf(f, "%15s %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu",
                    label, &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7], &v[8], &v[9]);

    fclose(f);

    if (ok < 5) return 0;
    if (strcmp(label, "cpu") != 0) return 0;

    unsigned long long sum = 0;
    for (int i = 0; i < 10; i++) sum += v[i];

    *out_total = sum;
    return 1;
}

// Function: read_rss_kb_from_status
// Parameters:
// int pid - process ID
// unsigned long* out_rss_kb - RSS in KB
// Output:
// Returns 1 on success (found VmRSS), 0 otherwise
// Notes:
// - Reads /proc/[pid]/status and finds line starting with "VmRSS:"
static int read_rss_kb_from_status(int pid, unsigned long *out_rss_kb) {
    if (!out_rss_kb) return 0;

    char path[128];
    snprintf(path, sizeof(path), "/proc/%d/status", pid);

    FILE *f = fopen(path, "r");
    if (!f) return 0;

    char line[256];
    while (fgets(line, sizeof(line), f)) {
        // Example: "VmRSS:\t  12345 kB"
        if (strncmp(line, "VmRSS:", 6) == 0) {
            unsigned long kb = 0;
            if (sscanf(line + 6, "%lu", &kb) == 1) {
                fclose(f);
                *out_rss_kb = kb;
                return 1;
            }
        }
    }

    fclose(f);
    return 0;
}

// Function: read_proc_stat_fields
// Parameters:
// int pid - process ID
// char* out_name - output name buffer
// size_t name_sz - capacity of out_name
// char* out_state - output state char
// unsigned long long* out_cpu_ticks - output utime+stime
// Output:
// Returns 1 on success, 0 on failure
// Notes:
// - Parses /proc/[pid]/stat which has tricky "(comm)" parentheses.
// - We extract:
//   pid, comm, state, utime (field 14), stime (field 15).
static int read_proc_stat_fields(int pid,
                                 char *out_name, size_t name_sz,
                                 char *out_state,
                                 unsigned long long *out_cpu_ticks) {
    if (!out_name || name_sz == 0 || !out_state || !out_cpu_ticks) return 0;

    char path[128];
    snprintf(path, sizeof(path), "/proc/%d/stat", pid);

    FILE *f = fopen(path, "r");
    if (!f) return 0;

    char buf[4096];
    if (!fgets(buf, sizeof(buf), f)) {
        fclose(f);
        return 0;
    }
    fclose(f);

    // Format begins: pid (comm) state ...
    // Find '(' and last ')'
    char *lpar = strchr(buf, '(');
    char *rpar = strrchr(buf, ')');
    if (!lpar || !rpar || rpar < lpar) return 0;

    // Extract comm (name) between parentheses
    size_t comm_len = (size_t)(rpar - lpar - 1);
    if (comm_len >= name_sz) comm_len = name_sz - 1;
    memcpy(out_name, lpar + 1, comm_len);
    out_name[comm_len] = '\0';

    // State is after ") "
    char *p = rpar + 2;
    if (!p || !*p) return 0;
    *out_state = *p;

    // Now we need utime (14) and stime (15).
    // We will tokenize fields starting from field 3 (state) already read,
    // but easiest: tokenize everything after rpar.
    // After rpar: " state ppid pgrp session ... utime stime ..."
    // We'll scan with sscanf while skipping.
    unsigned long long utime = 0, stime = 0;

    // Skip: state(1), ppid(2), pgrp(3), session(4), tty_nr(5),
    // tpgid(6), flags(7), minflt(8), cminflt(9), majflt(10),
    // cmajflt(11), then utime(12), stime(13) relative to this substring.
    // So we read: state char, then 11 unsigned longs/long longs, then utime, stime.

    char state;
    unsigned long long skip[11];

    int matched = sscanf(p,
                         "%c %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu",
                         &state,
                         &skip[0], &skip[1], &skip[2], &skip[3], &skip[4], &skip[5],
                         &skip[6], &skip[7], &skip[8], &skip[9], &skip[10],
                         &utime);

    if (matched < 13) return 0;

    // Need stime too. Re-scan including stime.
    matched = sscanf(p,
                     "%c %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu",
                     &state,
                     &skip[0], &skip[1], &skip[2], &skip[3], &skip[4], &skip[5],
                     &skip[6], &skip[7], &skip[8], &skip[9], &skip[10],
                     &utime, &stime);

    if (matched < 14) return 0;

    *out_cpu_ticks = utime + stime;
    return 1;
}

// Function: read_process_snapshot
// Parameters:
// ProcInfo* out - output array
// size_t cap - output capacity
// Output:
// Returns number of processes written to out
// Notes:
// - Iterates /proc, reads each numeric PID entry
size_t read_process_snapshot(ProcInfo *out, size_t cap) {
    if (!out || cap == 0) return 0;

    DIR *d = opendir("/proc");
    if (!d) return 0;

    size_t n = 0;
    struct dirent *ent;

    while ((ent = readdir(d)) != NULL) {
        if (!is_all_digits(ent->d_name)) continue;

        int pid = atoi(ent->d_name);
        if (pid <= 0) continue;

        ProcInfo pi;
        memset(&pi, 0, sizeof(pi));
        pi.pid = pid;

        if (!read_proc_stat_fields(pid, pi.name, sizeof(pi.name), &pi.state, &pi.cpu_ticks)) {
            continue; // process may have ended or permission denied
        }

        unsigned long rss = 0;
        if (read_rss_kb_from_status(pid, &rss)) {
            pi.rss_kb = rss;
        } else {
            pi.rss_kb = 0;
        }

        pi.cpu_percent = 0.0;

        out[n++] = pi;
        if (n >= cap) break;
    }

    closedir(d);
    return n;
}

// Function: compute_cpu_percent
// Parameters:
// ProcInfo* cur - current snapshot array (output cpu_percent)
// size_t cur_n - number of processes
// const ProcPrev* prev - previous pid->ticks array
// size_t prev_n - number of previous entries
// unsigned long long total_delta - system total ticks delta
// Output:
// Updates cur[i].cpu_percent
// Notes:
// - If pid not found in prev, cpu_percent becomes 0 for that cycle
void compute_cpu_percent(ProcInfo *cur, size_t cur_n,
                         const ProcPrev *prev, size_t prev_n,
                         unsigned long long total_delta) {
    if (!cur) return;

    if (total_delta == 0) {
        for (size_t i = 0; i < cur_n; i++) cur[i].cpu_percent = 0.0;
        return;
    }

    for (size_t i = 0; i < cur_n; i++) {
        unsigned long long old_ticks = 0;
        int found = 0;

        for (size_t j = 0; j < prev_n; j++) {
            if (prev[j].pid == cur[i].pid) {
                old_ticks = prev[j].last_cpu_ticks;
                found = 1;
                break;
            }
        }

        if (!found) {
            cur[i].cpu_percent = 0.0;
            continue;
        }

        unsigned long long delta = 0;
        if (cur[i].cpu_ticks >= old_ticks) delta = cur[i].cpu_ticks - old_ticks;

        cur[i].cpu_percent = 100.0 * ((double)delta / (double)total_delta);
    }
}

// Function: build_prev_table
// Parameters:
// const ProcInfo* cur - current snapshot
// size_t cur_n - number of processes
// ProcPrev* out_prev - output prev table
// size_t cap - capacity
// Output:
// Returns number of entries written
// Notes:
// - Stores pid and cpu_ticks for next compute
size_t build_prev_table(const ProcInfo *cur, size_t cur_n, ProcPrev *out_prev, size_t cap) {
    if (!cur || !out_prev || cap == 0) return 0;

    size_t n = (cur_n < cap) ? cur_n : cap;
    for (size_t i = 0; i < n; i++) {
        out_prev[i].pid = cur[i].pid;
        out_prev[i].last_cpu_ticks = cur[i].cpu_ticks;
    }
    return n;
}

// Function: sort_by_cpu_desc
// Parameters:
// ProcInfo* arr - array to sort
// size_t n - length
// Output:
// Sorts in-place by cpu_percent descending, then rss_kb descending
// Notes:
// - Uses simple O(n^2) sort (fine for small/medium process counts)
void sort_by_cpu_desc(ProcInfo *arr, size_t n) {
    if (!arr) return;

    for (size_t i = 0; i < n; i++) {
        size_t best = i;
        for (size_t j = i + 1; j < n; j++) {
            if (arr[j].cpu_percent > arr[best].cpu_percent) {
                best = j;
            } else if (arr[j].cpu_percent == arr[best].cpu_percent &&
                       arr[j].rss_kb > arr[best].rss_kb) {
                best = j;
            }
        }
        if (best != i) {
            ProcInfo tmp = arr[i];
            arr[i] = arr[best];
            arr[best] = tmp;
        }
    }
}
