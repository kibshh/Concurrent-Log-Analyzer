# Concurrent Log Analyzer

A small C++17 CLI that processes large text log files in parallel using
`std::thread`. It splits the file into contiguous chunks, lets each worker
accumulate its own statistics with no shared state, and merges per-thread
results into the global aggregate exactly once at the end (under a single
`std::lock_guard`). The result is a low-contention pipeline that scales with
thread count.

## Features

- Counts occurrences of common log levels: `ERROR`, `WARNING`/`WARN`, `INFO`, `DEBUG`
- Tracks frequency of full log messages and reports the top *N* (default 5)
- Optional filter to restrict processing to lines containing a given level
- Reports total lines processed and elapsed wall time
- Clean error handling for missing files / bad arguments (non-zero exit code)

## Project layout

```
.
├── CMakeLists.txt
└── src/
    ├── main.cpp        # CLI parsing + thread orchestration
    ├── LogParser.h/.cpp # Reads the file, partitions into chunks
    ├── Worker.h/.cpp    # Processes a chunk into a local Stats
    └── Stats.h/.cpp     # Aggregation + thread-safe merge wrapper
```

Each module has one job:

- **`LogParser`** — owns the file and the line buffer; produces an `N`-way
  contiguous partition.
- **`Worker`** — takes a `Chunk` and a read-only reference to the lines, returns
  a `Stats` with no shared state touched.
- **`Stats`** — per-thread aggregator. `SynchronizedStats` wraps it with a
  `std::mutex`; the lock is taken only on `merge` / `take`.

## Build

Requires CMake 3.14+ and a C++17 compiler (GCC, Clang, MSVC).

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

The binary is produced at `build/log_analyzer`.

## Usage

```bash
./build/log_analyzer <log_file> --threads <N> [--level <LEVEL>] [--top <N>]
```

| Flag | Description | Default |
|------|-------------|---------|
| `<log_file>` | Path to the log file (positional, required) | — |
| `--threads <N>` | Number of worker threads (≥ 1) | `1` |
| `--level <LEVEL>` | Only process lines containing `<LEVEL>` (e.g. `ERROR`) | none |
| `--top <N>` | Show top *N* most frequent messages | `5` |
| `-h`, `--help` | Print usage and exit | — |

### Example

```bash
./build/log_analyzer /var/log/app.log --threads 8 --top 10
./build/log_analyzer /var/log/app.log --threads 4 --level ERROR
```

Sample output:

```
=== Log Analysis Report ===
Total lines processed: 200000
Elapsed: 23 ms

Log levels:
  WARNING: 33171
  INFO: 100110
  ERROR: 16670
  DEBUG: 50049

Top 5 messages:
  1. [16766] 2026-05-02T10:00:00 INFO request timeout
  2. [16763] 2026-05-02T10:00:00 INFO file written
  ...
```

## Design notes

- **Why contiguous index ranges?** Workers receive a `Chunk{begin, end}` into a
  shared read-only `std::vector<std::string>`. No copies, no per-line handoff,
  no producer/consumer queue overhead.
- **Why per-thread `Stats`?** A single `std::lock_guard` per *thread* (not per
  *line*) eliminates contention on the hot path. The mutex shows up only in
  `SynchronizedStats::merge` at the very end of each worker.
- **RAII throughout.** `std::ifstream`, `std::lock_guard`, and `std::thread`
  (explicitly joined) own all resources. No raw `new`/`delete`.
- **Level detection.** Levels are matched as whole tokens — `ERRORLOG` won't
  count as `ERROR`. See `detectLevel` in [src/Stats.cpp](src/Stats.cpp).

## Limitations

- The whole file is loaded into memory as a `std::vector<std::string>`. For
  files larger than RAM, switch to a memory-mapped or streamed parser.
- Top-N ranking ties are broken alphabetically for stable output.

## License

MIT — see [LICENSE](LICENSE) (add one before publishing if you want a different
license).
