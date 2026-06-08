# Shell — Technical Documentation

Audience: an engineer preparing for a code review or pair programming session on the shell
sub-project. Assumes familiarity with POSIX system calls.

---

## Component map

| File | Responsibility | Public interface |
|---|---|---|
| `src/lexer.c` | Tokenises raw input into a typed token stream | `lexer_tokenize(input)` → `token_t**`; `lexer_free_tokens(tokens)` |
| `src/lexer.h` | Token type enum and `token_t` struct definition | `token_type_t`, `token_t` |
| `src/parser.c` | Builds a `pipeline_t` from the token stream | `parser_parse(tokens)` → `pipeline_t*`; `parser_free_pipeline(pl)` |
| `src/parser.h` | `command_t` and `pipeline_t` struct definitions | `command_t`, `pipeline_t` |
| `src/executor.c` | Fork/exec lifecycle, pipe chaining, I/O redirection | `executor_run(pipeline, history)` → exit status |
| `src/executor.h` | Executor declaration | `executor_run` |
| `src/builtins.c` | `cd`, `exit`, `history` — always run in the parent | `is_builtin(cmd)` → int; `run_builtin(cmd, history)` → exit status |
| `src/builtins.h` | Built-in declarations | `is_builtin`, `run_builtin` |
| `src/history.c` | Circular buffer of command strings | `history_init`, `history_add`, `history_print`, `history_free` |
| `src/history.h` | `history_t` struct and `HISTORY_MAX` constant | `history_t` |
| `src/main.c` | REPL loop, background zombie reaping | `main()` |
| `tests/run_tests.sh` | Test driver; sources the three test files and prints results | — |
| `tests/test_builtins.sh` | Built-in command test cases | — |
| `tests/test_pipes.sh` | Pipe chaining test cases | — |
| `tests/test_redirection.sh` | I/O redirection test cases | — |

---

## Lexer internals

**Entry point:** `lexer_tokenize(const char *input)` returns a heap-allocated,
`TOKEN_EOF`-terminated `token_t**` array. The input string is never modified.

**Internal storage:** a `token_vec_t` (dynamic array) starts with capacity 16 and doubles
on overflow via `realloc`. At return it is `realloc`'d to exactly `len` elements so there
is no wasted capacity in the caller's hands.

**Scan loop** — the scanner advances a pointer `p` over the input one character at a time:

1. **Whitespace** — `isspace(*p)` → skip, advance.
2. **Quoted string** — on `'` or `"`, record `quote`, advance past it, record `start`,
   advance until `*p == quote` or `\0`, push a `TOKEN_WORD` containing `[start, p)`,
   advance past the closing quote. No escape handling; the content is copied verbatim.
3. **`>>`** — `p[0]=='>' && p[1]=='>'` → push `TOKEN_REDIR_APPEND`, advance 2. Tested
   before single `>` so the longer match wins.
4. **`>`** → push `TOKEN_REDIR_OUT`, advance 1.
5. **`<`** → push `TOKEN_REDIR_IN`, advance 1.
6. **`|`** → push `TOKEN_PIPE`, advance 1.
7. **`&`** → push `TOKEN_BACKGROUND`, advance 1.
8. **Word** — any run of characters that are not whitespace or metacharacters
   (`|<>&'"`) → `make_token(TOKEN_WORD, start, len)`, advance past the run.

**`make_token`** — allocates a `token_t` on the heap and, for `TOKEN_WORD`, a separate
heap buffer for the value (copied with `memcpy` + null-terminator). Operator tokens
(`PIPE`, `REDIR_*`, `BACKGROUND`, `EOF`) have `value = NULL`.

**Memory ownership** — the lexer owns every `token_t` and every `value` string. The parser
reads `value` pointers without copying them. `lexer_free_tokens` must be called after
`parser_free_pipeline` to avoid use-after-free.

---

## Parser internals

**Entry point:** `parser_parse(token_t **tokens)` returns a heap-allocated `pipeline_t`.

**Pipeline construction** — the parser uses a `cmd_vec_t` (dynamic array of `command_t*`)
and one `current` command pointer:

- `TOKEN_WORD` → `command_push_arg(current, tok->value)` — appends the pointer (no copy)
  to `current->argv`, growing the array by 8 slots every time `argc` is a multiple of 7
  (so there is always room for the `NULL` terminator at `argv[argc]`).
- `TOKEN_PIPE` → finalise `current`, push it onto `cv`, allocate a fresh `command_t`.
- `TOKEN_REDIR_IN` → peek at `tokens[i+1]`; if it is a word, advance `i` and set
  `current->infile = tokens[i]->value`.
- `TOKEN_REDIR_OUT` / `TOKEN_REDIR_APPEND` → same pattern; set `current->outfile` and
  `current->append` accordingly.
- `TOKEN_BACKGROUND` → set `current->background = 1`. This flag propagates to the last
  command in the pipeline (the only one that can be backgrounded in this implementation).
- `TOKEN_EOF` → loop exits.

After the loop, `current` is pushed to `cv`. The final `pipeline_t` takes ownership of
`cv.data` via `realloc`.

**Memory ownership** — `argv` entries are pointers into lexer-owned token values, not copies.
`parser_free_pipeline` frees `cmd->argv` (the array), each `command_t`, `pipeline->commands`,
and `pipeline` itself. It does **not** free any strings, because it does not own them.

---

## Executor internals

### Single-command path (`run_single`)

```
if is_builtin → run_builtin (in parent, returns)
fork()
  child:
    apply_redirections()    // open file, dup2 onto stdin/stdout, close fd
    execvp(argv[0], argv)   // replace child image
    perror(); _exit(127)    // execvp failed
  parent:
    if background: print pid, return 0
    waitpid(pid, &status, 0)
    return WEXITSTATUS(status)
```

### Pipeline path (`run_pipeline`) — step by step

Given N commands:

**Step 1 — allocate pipes before forking:**
```c
int (*pipes)[2] = malloc(n_pipes * sizeof(*pipes));
for (int i = 0; i < n_pipes; i++)
    pipe(pipes[i]);
```
All pipes exist in the parent before any `fork`. This guarantees that every child inherits
every pipe's file descriptors and can close them.

**Step 2 — fork each child in order:**

For child `i`:
```
if i > 0:   dup2(pipes[i-1][0], STDIN_FILENO)   // read from left pipe
if i < n-1: dup2(pipes[i][1],   STDOUT_FILENO)  // write to right pipe
close_all_pipes(pipes, n_pipes)                  // drop all raw fds
apply_redirections(cmd)                          // file redirections override pipes
execvp(...)
_exit(127)
```

`close_all_pipes` is called after `dup2`, not before. After `dup2` the needed fd is
duplicated onto stdin/stdout; closing the original does not close the duplicated target.

**Step 3 — parent closes all pipes:**
```c
close_all_pipes(pipes, n_pipes);
free(pipes);
```
If the parent does not close its copies of the write ends, downstream children never see
EOF and block forever.

**Step 4 — reap in a separate loop:**
```c
for (int i = 0; i < n; i++) {
    waitpid(pids[i], &status, 0);
    ...
}
```
All forks happen first; then all waits. Interleaving fork and waitpid would cause the
parent to block before launching subsequent children, serialising the pipeline.

### Background process reaping (`main.c`)

```c
static void reap_background(void) {
    int status;
    while (waitpid(-1, &status, WNOHANG) > 0)
        ;
}
```

Called once per REPL iteration before printing the prompt. `WNOHANG` returns immediately
if no child has exited. `pid = -1` matches any child. The loop drains all finished children
in one pass.

---

## Memory model

The lifecycle of a single command `echo hello | cat`:

```
lexer_tokenize("echo hello | cat")
  ├─ token_t** tokens  [heap, 6 slots: echo, hello, |, cat, EOF + array]
  ├─ token_t  {WORD, "echo"}   ← value heap-allocated
  ├─ token_t  {WORD, "hello"}  ← value heap-allocated
  ├─ token_t  {PIPE, NULL}
  ├─ token_t  {WORD, "cat"}    ← value heap-allocated
  └─ token_t  {EOF,  NULL}

parser_parse(tokens)
  ├─ pipeline_t  [heap]
  ├─ command_t   {argv=["echo","hello",NULL], argc=2}  ← argv heap, values borrowed
  └─ command_t   {argv=["cat",NULL], argc=1}           ← argv heap, value borrowed

executor_run(pipeline, ...)
  └─ run_pipeline():
       pipes[1][2]  [heap, freed before return]
       pids[2]      [heap, freed before return]

parser_free_pipeline(pipeline)
  ├─ free(cmd->argv)    [frees the argv array, not the strings]
  ├─ free(cmd)
  ├─ free(pipeline->commands)
  └─ free(pipeline)

lexer_free_tokens(tokens)
  ├─ free(token->value)  [frees "echo", "hello", "cat"]
  ├─ free(token)         [frees each token_t struct]
  └─ free(tokens)        [frees the pointer array]
```

Invariant: `parser_free_pipeline` must be called before `lexer_free_tokens`. The parser
holds borrowed pointers into lexer-owned strings; freeing the tokens first would leave
dangling pointers in the argv arrays (even though they are not dereferenced after
`executor_run` returns, freeing in wrong order is still undefined behaviour).

---

## Test coverage

| Test case | File | What it exercises | Expected outcome |
|---|---|---|---|
| `cd /tmp then pwd` | `test_builtins.sh` | `cd` changes the working directory; `pwd` reflects it | `/private/tmp` (macOS) |
| `cd - returns to previous dir` | `test_builtins.sh` | OLDPWD tracking; `cd -` restores prior directory | original working dir |
| `cd with no argument does not crash` | `test_builtins.sh` | `cd` with `argc==1` returns 0 silently | empty output, no crash |
| `history shows entered commands` | `test_builtins.sh` | History records each input line; `history` prints them numbered | numbered list of prior commands |
| `exit terminates cleanly` | `test_builtins.sh` | `exit` built-in calls `exit(0)` without hanging | shell exits, empty stdout |
| `exit returns code 0` | `test_builtins.sh` | Exit status propagates to the parent process | `$?` == 0 |
| `echo hello | cat` | `test_pipes.sh` | Two-command pipeline; stdout of first is stdin of second | `hello` |
| `two-command pipe with cut` | `test_pipes.sh` | Field splitting across a pipe | `hello` |
| `three-command pipeline (sort -r)` | `test_pipes.sh` | N=3 pipeline; two pipes, three forks | `c\nb\na` |
| `true | echo done` | `test_pipes.sh` | Left side produces no output; right side is unaffected | `done` |
| `> creates/truncates file` | `test_redirection.sh` | `O_CREAT | O_TRUNC`; subsequent `cat` reads it back | `hello` |
| `>> appends to file` | `test_redirection.sh` | `O_APPEND` does not truncate existing content | `hello\nworld` |
| `< reads from file` | `test_redirection.sh` | stdin redirected from a file | file contents |
| `redirect to bad path prints error, no crash` | `test_redirection.sh` | `open()` fails; child calls `perror` and `_exit(1)` without crashing parent | empty stdout, non-zero child status |
