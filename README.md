# Linux Process Monitor (mini top) - C

A simple Linux-only CLI program that reads `/proc` and displays a live process table:
PID, name, state, RSS (KB), and CPU%.

## Notes
Linux only (requires /proc).
CPU% is computed from deltas between snapshots:
CPU% = 100 * (proc_delta_ticks / total_delta_ticks).
Press Ctrl+C to quit.