#ifndef BUILTINS_H
#define BUILTINS_H

#include "parser.h"
#include "history.h"

/* Returns 1 if cmd is the name of a built-in command, 0 otherwise. */
int is_builtin(const char *cmd);

/* Dispatches to the appropriate built-in and returns its exit status.
   Built-ins always run in the parent process. */
int run_builtin(command_t *cmd, history_t *history);

#endif /* BUILTINS_H */
