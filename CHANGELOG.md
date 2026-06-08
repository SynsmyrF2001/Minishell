# Changelog

## [Phase 3] — Documentation and Portfolio Presentation

### Added

- Comprehensive README with architecture diagrams, build instructions, usage examples,
  engineering decisions, and known limitations
- `shell/docs/SHELL.md`: component map, lexer/parser/executor internals, memory model,
  test coverage table
- `threadpool/docs/THREADPOOL.md`: design rationale, worker state machine, synchronization
  inventory, future mechanics, shutdown sequence, test coverage table
- `.gitignore` audit: binaries, object files, `.dSYM` bundles, editor files, `catch2`
  header excluded; `*.log`, `.vscode/`, `.idea/`, `*.swp`, `*~` added
- Project complete: shell + thread pool fully built, tested, and documented

## [Phase 2] — C++ Thread Pool

### Added

- `ThreadPool` class with per-thread local deques and global fallback queue
- Work-stealing scheduler: LIFO local pop, FIFO cross-thread steal
- `std::packaged_task` + `std::future` support for value-returning tasks
- Graceful shutdown: drains all queued tasks before joining threads
- `queued_` atomic counter in the sleep predicate so workers wake for local-queue submissions (not only global-queue)
- Catch2 test suite: 5 cases covering single result, bulk correctness, concurrency, shutdown drain, future values
- Zero data races under ThreadSanitizer (`make -C threadpool tsan`)
- Demo program showing concurrent execution and out-of-order task completion

## [Phase 1] — Unix Shell Core

### Added

- Lexer: tokenizes raw input into typed token stream; handles single/double quoted strings, operators (`|`, `<`, `>`, `>>`, `&`), no `strtok`
- Parser: constructs `pipeline_t` from token stream; `argv` entries reference token values (no strdup); no double-free with lexer
- Executor: fork/exec lifecycle, pipe chaining (`N-1` pipes for `N` commands), I/O redirection (`<`, `>`, `>>`), `_exit` in children
- Built-ins: `cd` (with OLDPWD tracking for `cd -`), `exit` (Valgrind-clean), `history`
- History: circular buffer, `HISTORY_MAX=100`, `strdup` entries, proper free
- REPL with background process reaping via `WNOHANG` before each prompt
- Test harness: `test_builtins.sh`, `test_pipes.sh`, `test_redirection.sh` driven by `run_tests.sh`
- `shell/Makefile` with `all`, `debug` (ASAN/UBSAN), `valgrind`, `test`, `clean` targets
- Top-level `Makefile` delegating to `shell/` and `threadpool/` sub-projects
