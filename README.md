# MiniShell

A POSIX-compliant Unix shell in C and a C++ thread pool with work-stealing scheduler. Portfolio project targeting the Apple Software Engineering Internship (Core OS / Systems track).

---

## Architecture — Shell

```
stdin
  │
  ▼
main.c (REPL)
  │  fgets → strip newline → history_add
  │
  ├─► lexer_tokenize()       token_t** — typed token stream
  │
  ├─► parser_parse()         pipeline_t — one command_t per pipe segment
  │
  └─► executor_run()
        │
        ├─ is_builtin? ──► run_builtin()   (cd, exit, history — parent process)
        │
        └─ fork/exec
             │  single cmd: fork → execvp, waitpid (or register background pid)
             └─ pipe chain: pipe() × (N-1), fork × N, dup2, close all fds, waitpid × N
```

### Component responsibilities

| File | Responsibility |
|---|---|
| `lexer.c` | Raw string → typed `token_t` array. No `strtok`. Handles quotes. |
| `parser.c` | Tokens → `pipeline_t` / `command_t`. Owns no strings. |
| `executor.c` | Fork/exec lifecycle, pipe chaining, I/O redirection. |
| `builtins.c` | `cd` (with OLDPWD), `exit`, `history`. Always runs in parent. |
| `history.c` | Circular buffer, `HISTORY_MAX=100`, `strdup` entries. |
| `main.c` | REPL loop, background zombie reaping via `WNOHANG`. |

---

## Build

```bash
# Build the shell
make -C shell

# Build with AddressSanitizer + UBSan
make -C shell debug

# Run all tests
make -C shell test

# Check for memory leaks
make -C shell valgrind

# Clean build artifacts
make -C shell clean
```

---

## Quick start

```bash
make -C shell
./shell/minishell
```

```
streamline$ echo hello | tr a-z A-Z
HELLO
streamline$ ls -l | head -3
streamline$ echo hi > /tmp/out.txt && cat /tmp/out.txt
hi
streamline$ sleep 2 &
[12345]
streamline$ history
  1  echo hello | tr a-z A-Z
  ...
streamline$ exit
```

---

## Known limitations

- No signal handling for Ctrl-C (SIGINT not caught; kills the shell)
- No job control beyond basic background execution (`&`)
- No globbing (`*.c` is passed as a literal argument)
- No environment variable expansion (`$HOME`, `$?`)

---

## Thread pool (Phase 2 — placeholder)

A C++ thread pool with mutex-protected task queue and work-stealing scheduler. Implementation begins in Phase 2.

---

## License

MIT
