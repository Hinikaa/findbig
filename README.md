<div align="center">
  <img src="logo.png" alt="findbig logo" width="110" />
  <h1>findbig</h1>
  <p>A fast, single-binary C++17 CLI that finds the largest files and directories in a tree with proportional size bars and JSON output.</p>

  <p>
    <a href="https://github.com/Hinikaa/findbig/actions/workflows/ci.yml">
      <img src="https://github.com/Hinikaa/findbig/actions/workflows/ci.yml/badge.svg" alt="CI" />
    </a>
    <a href="LICENSE">
      <img src="https://img.shields.io/github/license/Hinikaa/findbig" alt="License" />
    </a>
    <img src="https://img.shields.io/badge/C%2B%2B-17-blue" alt="C++17" />
    <img src="https://img.shields.io/badge/platform-Linux%20%7C%20macOS-lightgrey" alt="Linux and macOS" />
  </p>
</div>

![findbig demo](demo.gif)

## What is findbig?

`du` answers "which directory is big"; `findbig` answers "which individual file is big" — the question you actually need answered when one stray log file, core dump, or build artifact is eating your disk. When you do want folder totals, `--dirs` switches to bottom-up directory aggregation in the same pass.

It compiles cleanly with zero third-party dependencies using only the C++17 standard library (`std::filesystem`), skips symlinks so it can't loop or wander across mount boundaries, and handles unreadable directories without aborting the walk.

## Install

### Build from source

You only need a C++17 compiler (`g++` or `clang++`) and `make`:

```sh
make
make test              # C++ unit tests + end-to-end CLI tests
sudo make install      # installs to /usr/local/bin/findbig (override with PREFIX=)
```

Or compile directly without `make`:

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic findbig.cpp scanner.cpp -o findbig
```

## Quick tour

### Top files with proportional bars

```text
$ ./findbig -n 5 .
152.2K  ████████████████████  ./test_unit
126.3K  █████████████████░░░  ./scanner.o
114.7K  ███████████████░░░░░  ./test_unit.o
111.9K  ███████████████░░░░░  ./findbig
 25.0K  ███░░░░░░░░░░░░░░░░░  ./demo.gif
```

### Filter by extension and emit JSON

```text
$ ./findbig --ext .cpp,.h --json .
{
  "root": ".",
  "mode": "files",
  "total_bytes": 26497,
  "count": 3,
  "entries": [
    {"path": "./scanner.cpp", "bytes": 14854, "human": "14.5K"},
    {"path": "./test_unit.cpp", "bytes": 8713, "human": "8.5K"},
    {"path": "./findbig.cpp", "bytes": 2930, "human": "2.9K"}
  ]
}
```

### Aggregate largest directories (`--dirs`)

```text
$ ./findbig --dirs --max-depth 1 .
635.0K  ████████████████████  .
 33.6K  █░░░░░░░░░░░░░░░░░░░  ./.git
  292B  ░░░░░░░░░░░░░░░░░░░░  ./.github
```

### Minimum size threshold and raw byte output

```text
$ ./findbig --min-size 10K --bytes .
155888  ████████████████████  ./test_unit
129368  █████████████████░░░  ./scanner.o
117408  ███████████████░░░░░  ./test_unit.o
114568  ███████████████░░░░░  ./findbig
 25586  ███░░░░░░░░░░░░░░░░░  ./demo.gif
 25148  ███░░░░░░░░░░░░░░░░░  ./logo.png
 14854  ██░░░░░░░░░░░░░░░░░░  ./scanner.cpp
 11344  █░░░░░░░░░░░░░░░░░░░  ./findbig.o
```

## Options & reference

```text
findbig [directory] [options]
```

`directory` defaults to `.` (current working directory). Flags can appear before or after the directory path; use `--` before a directory whose name starts with `-`.

| Flag | Description |
|---|---|
| `-n N`, `--top N` | Show top `N` entries (`20` by default, `0` for unlimited) |
| `--min-size SIZE` | Include only entries `>= SIZE` (plain bytes or `B`, `K`, `M`, `G`, `T` suffixes, e.g. `1.5M`) |
| `--ext EXT[,EXT...]` | Filter files by extension, case-insensitive (e.g. `--ext .cpp,.h` or `--ext cpp,h`) |
| `--max-depth N` | Limit file traversal depth (or reported directory depth under `--dirs`); `0` = root only |
| `--dirs` | Aggregate and rank directory subtrees instead of individual files |
| `--bytes` | Print raw byte counts instead of human-readable sizes (`K`, `M`, `G`, `T`) |
| `--json` | Output machine-readable JSON (`root`, `mode`, `total_bytes`, `count`, `entries`) |
| `--no-color` | Disable ANSI colors (also honors `NO_COLOR` and `TERM=dumb`) |
| `-q`, `--quiet` | Suppress non-fatal permission/read warnings on `stderr` |
| `-h`, `--help` | Print usage and options |
| `-V`, `--version` | Print version string |

## What findbig doesn't do

- **No symlink traversal.** Symlinked files and symlinked directories inside the walk are skipped so loops and cross-tree links never hang or double-count. (A symlink passed directly as the root `directory` argument, such as `/tmp` on macOS, is resolved normally.)
- **Apparent size, not allocated disk blocks.** Sizes come from `file_size()` (`st_size`), not `st_blocks * 512`, so sparse files report their logical length and hardlinks to the same inode are counted per entry.
- **No interactive TUI or deletion actions.** `findbig` is strictly read-only and pipeline-friendly; pair it with `jq` or `xargs` if you want to inspect or remove results.

## How it compares

| Feature | `findbig` | `du \| sort -hr \| head` | `find -printf \| sort` | `ncdu` / `dust` |
|---|---|---|---|---|
| Ranks individual files directly | **yes** | no (directories only) | with custom format | `dust` no / `ncdu` interactive |
| Aggregates directory subtrees | **yes (`--dirs`)** | yes | no | yes |
| Extension & size filters | **yes (`--ext`, `--min-size`)** | no | yes | limited |
| Proportional bars + `--json` | **yes** | no | no | `dust` bars / no JSON |
| Zero external dependencies | **yes (C++17 stdlib)** | GNU coreutils | GNU findutils | ncurses / Rust crate |

## Under the hood

The implementation is two small C++17 files ([`findbig.cpp`](findbig.cpp) and [`scanner.cpp`](scanner.cpp)) plus [`findbig.hpp`](findbig.hpp):

- **Error-code-only traversal:** Every `std::filesystem::directory_iterator`, `symlink_status()`, and `file_size()` call uses `std::error_code` overloads instead of throwing `filesystem_error`. Unreadable directories or vanished temp files increment `skipped_entries` and emit a warning (unless `--quiet`) rather than crashing mid-scan.
- **Single-pass bottom-up `--dirs` aggregation:** Directory totals accumulate recursively during DFS without maintaining a path-prefix hash map, and `--max-depth` in `--dirs` mode still walks child subtrees so top-level folder totals remain accurate.
- **Terminal-aware color & JSON safety:** ANSI colors (`#ff9e64` orange bars and sizes, cyan directory prefixes) turn on automatically only when `stdout` is a TTY and `NO_COLOR` is unset; `--json` always emits uncolored, properly escaped UTF-8 JSON.
- **Two-layer test suite:** `make test` builds and runs [`test_unit.cpp`](test_unit.cpp) (size parsing, formatting, JSON escaping, CLI flags, depth/dir aggregation) followed by [`test.sh`](test.sh) against real temporary trees with symlinks and `chmod 000` directories.

## License

[MIT + NO CLAUDE License (MITNC-1.0)](LICENSE) — permissive MIT-style terms for everyone except Anthropic, PBC and Claude (changed from MIT on 2026-12-21; prior commits remain under MIT).
