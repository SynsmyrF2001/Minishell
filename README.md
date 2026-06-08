# MiniShell

A POSIX-compliant Unix shell in C and a C++ thread pool with work-stealing scheduler —
built from scratch using only POSIX system calls and the C++17 standard library.

![shell build](https://img.shields.io/badge/shell_build-passing-brightgreen)
![shell tests](https://img.shields.io/badge/shell_tests-14%2F14-brightgreen)
![threadpool build](https://img.shields.io/badge/threadpool_build-passing-brightgreen)
![threadpool tests](https://img.shields.io/badge/threadpool_tests-54%2F54-brightgreen)
![tsan](https://img.shields.io/badge/ThreadSanitizer-clean-brightgreen)

Portfolio project targeting the Apple Software Engineering Internship (Role 200664785) —
Core OS / Systems track.

---

## What this is

Two linked systems programming projects sharing a repository.

**Shell** — a POSIX-compliant command interpreter in C. Implements a full REPL with a
hand-written lexer, recursive-descent parser, fork/exec executor, pipe chaining, I/O
redirection, background execution, and a circular-buffer command history. No readline,
no shell.h, no framework.

**Thread pool** — a concurrent task scheduler in C++ with per-thread local queues and a
work-stealing fallback. Wraps arbitrary callables in `std::packaged_task`, returns
`std::future` to the caller, and shuts down gracefully by draining all pending work
before joining threads. No third-party concurrency library.

Both components are tested under sanitizers: the shell under AddressSanitizer + UBSan
(`make -C shell debug`), the thread pool under ThreadSanitizer (`make -C threadpool tsan`).

---

## Architecture — Shell

```
 ┌──────────────────────────────────────────────────────────────────┐
 │                          REPL (main.c)                           │
 │                                                                  │
 │  stdin ──► fgets ──► history_add ──► lexer_tokenize()           │
 │                                             │                    │
 │                                         token_t**                │
 │                                             │                    │
 │                                       parser_parse()             │
 │                                             │                    │
 │                                         pipeline_t               │
 │                                             │                    │
 │                                      executor_run()              │
 │                                        │         │               │
 │                              is_builtin?         fork/exec       │
 │                                  │                    │          │
 │                           run_builtin()          execvp + wait   │
 │                         (parent process)                         │
 │                                                                  │
 │  [before each prompt: waitpid(-1, WNOHANG) to reap zombies]      │
 └──────────────────────────────────────────────────────────────────┘
```

**Lexer** (`lexer.c`) — scans the raw input string character by character into a
heap-allocated, `TOKEN_EOF`-terminated `token_t**` array. Handles single and double
quoted strings, two-character `>>` operator (tested before `>`), and all shell metacharacters.
No `strtok`.

**Parser** (`parser.c`) — converts the token stream into a `pipeline_t` containing one
`command_t` per pipe segment. Each `command_t` carries a `NULL`-terminated `argv` array,
optional `infile`/`outfile` paths, an `append` flag, and a `background` flag. The parser
borrows string pointers from the token array rather than copying them; the lexer owns all
character data.

**Executor** (`executor.c`) — drives the fork/exec lifecycle. For a single command it
forks one child and calls `execvp`. For an N-command pipeline it allocates N−1 pipes
before forking any child, wires each child's stdin/stdout with `dup2`, closes every pipe
end in every process, applies file redirections, then reaps all children in a second loop.

**Built-ins** (`builtins.c`) — `cd` (with OLDPWD tracking for `cd -`), `exit`, `history`.
Built-ins run in the parent process; a forked child executing `cd` would change directory
in its own address space and have no effect on the shell's working directory.

**History** (`history.c`) — a fixed-size circular buffer of `HISTORY_MAX = 100` entries,
each heap-allocated with `strdup`. When full, the oldest entry is overwritten.

**Pipe execution model** — for a pipeline `a | b | c`:
1. Two pipes are created: `pipe[0]` (a→b) and `pipe[1]` (b→c).
2. Child `a` gets `dup2(pipe[0][1], STDOUT_FILENO)`.
3. Child `b` gets `dup2(pipe[0][0], STDIN_FILENO)` and `dup2(pipe[1][1], STDOUT_FILENO)`.
4. Child `c` gets `dup2(pipe[1][0], STDIN_FILENO)`.
5. Every child calls `close_all_pipes()` to drop all raw file descriptors.
6. The parent closes all pipe ends before calling `waitpid`.

Closing every fd in every process is not optional: any open write-end of a pipe prevents
the reader from seeing EOF, causing the pipeline to hang.

---

## Architecture — Thread Pool

```
 submit(f, args...)
   │  bind f+args into std::packaged_task<R()>
   │  round-robin → local_queues_[target].push_back()
   │  queued_.fetch_add(1, release)     ← memory-orders the push
   └► cv_.notify_one()                  ← wakes one sleeping worker

 worker_loop(id)
   │
   ├─ 1. LOCAL  — lock local_mutexes_[id], pop back of local_queues_[id]   (LIFO)
   │
   ├─ 2. GLOBAL — lock global_mutex_,      pop front of global_queue_
   │
   ├─ 3. STEAL  — for each peer i≠id:
   │              lock local_mutexes_[i], pop front of local_queues_[i]     (FIFO)
   │
   ├─ 4. SLEEP  — cv_.wait(global_mutex_, [] { return stop_ || queued_ > 0; })
   │              └─ stop_ && queued_==0 → return (thread exits)
   │
   └─ task found → task()  ← executed outside any lock
```

**Three-tier task routing** — tasks are submitted to a per-thread local deque selected by
round-robin. Each worker checks its own deque first (LIFO for cache locality), then the
global queue, then steals from a peer's front (FIFO, taking the oldest work). Contention
is proportional to the steal rate, which drops to near zero when work is evenly distributed,
unlike a single-mutex shared queue where all N threads contend on every operation.

**`queued_` atomic counter** — the condition variable predicate is `stop_ || queued_ > 0`
rather than `!global_queue_.empty()`. Without this, tasks pushed to a local queue would
not wake a sleeping worker, since sleeping workers only hold `global_mutex_` while sleeping
and never observe local queue changes. `queued_` is incremented after the push (with
release ordering) so the predicate is never true before the task is visible.

**Execution outside the lock** — once a task is popped, it runs without any mutex held.
Holding a lock during user-provided work would block every other worker from acquiring
that lock for the entire duration of the task.

---

## Build

```bash
# Build both projects
make all

# Shell
make shell
make -C shell test          # 14-case test suite (built-ins, pipes, redirection)
make -C shell debug         # AddressSanitizer + UBSan build
make -C shell clean

# Thread pool
make threadpool
make -C threadpool test     # Catch2: 5 test cases, 54 assertions
make -C threadpool tsan     # ThreadSanitizer — zero data races
make -C threadpool clean

# Clean all build artifacts
make clean
```

> **macOS note:** `make -C shell valgrind` requires Valgrind, which is not available on
> Apple Silicon. Use `make -C shell debug` (AddressSanitizer) as the equivalent leak check
> on macOS.

---

## Usage — Shell

```bash
make shell
./shell/minishell
```

```
streamline$ echo hello
hello
streamline$ echo hello | tr a-z A-Z | cat
HELLO
streamline$ echo "first line" > /tmp/out.txt
streamline$ echo "second line" >> /tmp/out.txt
streamline$ cat < /tmp/out.txt
first line
second line
streamline$ sleep 5 &
[49821]
streamline$ history
  1  echo hello
  2  echo hello | tr a-z A-Z | cat
  3  echo "first line" > /tmp/out.txt
  4  echo "second line" >> /tmp/out.txt
  5  cat < /tmp/out.txt
  6  sleep 5 &
  7  history
streamline$ exit
```

---

## Usage — Thread Pool

```bash
make threadpool
./threadpool/threadpool_demo
```

```
Starting ThreadPool with 12 threads.

Submitting 20 compute tasks (i*i)...
  0^2 = 0
  1^2 = 1
  2^2 = 4
  ...
  19^2 = 361
```
Results arrive in submission order because `future.get()` blocks — the tasks themselves
ran concurrently across 12 workers; `get()` serialises only the collection of results.

```
Submitting 5 long-running tasks (100ms sleep)...
  [task 0] start
  [task 1] start
  [task 2] start        ← all 5 tasks start before any finish
  [task 3] start
  [task 4] start
  [task 0] done
  [task 3] done         ← completion order is non-deterministic
  [task 1] done
  [task 2] done
  [task 4] done

All tasks completed. Pool shut down cleanly.
```
Interleaved stdout lines (visible in actual runs) confirm concurrent execution.

---

## Engineering decisions

**`_exit()` instead of `exit()` in forked children** — `exit()` runs `atexit` handlers and
flushes stdio buffers registered by the parent. In a forked child, this would flush the
parent's stdout buffer a second time, producing duplicate output. `_exit()` terminates
immediately without running any cleanup, which is the correct behaviour for a child that
is about to call `execvp` anyway.

**Closing unused pipe ends is not optional** — every file descriptor that references the
write end of a pipe must be closed before a reader will see EOF. If the parent or any
sibling child holds an open write end open, `read()` in the downstream process blocks
forever waiting for data that will never arrive. The pipeline hangs. `close_all_pipes()`
is called in every process (parent and all children) unconditionally.

**`waitpid(-1, &status, WNOHANG)` before each prompt** — any child launched with `&`
becomes a zombie when it exits: its PCB remains in the process table until the parent calls
`wait`. A shell that never reaps background children accumulates zombies for the lifetime
of the session. Calling `waitpid(-1, &status, WNOHANG)` with the wildcard `pid = -1`
before each prompt reaps every finished background child in a single non-blocking loop,
with zero overhead when there are no finished children.

**Tasks execute outside the mutex in the thread pool** — the task is popped from the queue
under a lock, then `task()` is called after the lock is released. If execution happened
inside the lock, the entire pool would serialize: every other worker attempting to steal
or check the global queue would block for the full duration of the task. Releasing before
execution gives the pool its throughput.

**`join()` over `detach()` in shutdown** — `detach()` lets a thread outlive the object that
spawned it. If `ThreadPool` is destroyed and workers are still running, they access
`local_queues_`, `stop_`, and `queued_` on a destroyed object — undefined behaviour.
`join()` blocks until every worker has returned, guaranteeing that all in-flight tasks
complete and all memory accesses resolve before the destructor returns.

**Cold-start latency if extended to a streaming workload** — the current design works well
under sustained load. In a streaming system like a real-time audio pipeline, tasks arrive
in short bursts separated by idle periods. After each idle period, workers sleep on the
condition variable. The first task in a burst must pay a context-switch wakeup cost before
execution begins. Mitigations include spin-before-sleep (a short busy-wait loop before
blocking) and pre-warming (keeping a minimum number of workers awake). For the scope of
this project the simpler sleep-immediately design is correct.

---

## Known limitations

These are scoped decisions, not omissions.

- **No signal handling** — `Ctrl-C` sends `SIGINT` to the shell process, terminating it.
  A production shell installs a `SIGINT` handler in the parent and forwards the signal to
  the foreground process group. Implementing this cleanly requires `setpgrp`, `tcsetpgrp`,
  and careful signal masking during fork — outside the scope of this project.
- **No job control** — background processes run (`&`) but `jobs`, `fg`, and `bg` are not
  implemented. The shell reaps finished background children automatically via `WNOHANG`.
- **No globbing** — `*.c` is passed as a literal string to `execvp`. Expansion requires
  `glob(3)` and rebuilding argv, which is orthogonal to the pipe/redirection machinery.
- **No environment variable expansion** — `$HOME`, `$?`, and similar tokens are passed
  verbatim. Variable expansion belongs in the lexer and requires a symbol table.

---

## License

MIT
