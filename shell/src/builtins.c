#include "builtins.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>

/* Remembers the directory before the most recent cd so that cd - works. */
static char s_oldpwd[PATH_MAX] = "";

int is_builtin(const char *cmd)
{
    return (strcmp(cmd, "cd")      == 0 ||
            strcmp(cmd, "exit")    == 0 ||
            strcmp(cmd, "history") == 0);
}

/* ---- cd ------------------------------------------------------------------ */

static int builtin_cd(command_t *cmd)
{
    /* Save current directory before changing. */
    char cwd[PATH_MAX];
    if (getcwd(cwd, sizeof(cwd)) == NULL) {
        perror("cd: getcwd");
        return 1;
    }

    const char *target;

    if (cmd->argv[1] == NULL) {
        /* cd with no argument: do nothing (bash goes HOME; we stay put). */
        return 0;
    }

    if (strcmp(cmd->argv[1], "-") == 0) {
        if (s_oldpwd[0] == '\0') {
            fprintf(stderr, "cd: OLDPWD not set\n");
            return 1;
        }
        target = s_oldpwd;
    } else {
        target = cmd->argv[1];
    }

    if (chdir(target) != 0) {
        perror(target);
        return 1;
    }

    /* Update OLDPWD only on success. */
    strncpy(s_oldpwd, cwd, sizeof(s_oldpwd) - 1);
    s_oldpwd[sizeof(s_oldpwd) - 1] = '\0';
    return 0;
}

/* ---- exit ----------------------------------------------------------------- */

static int builtin_exit(history_t *history)
{
    history_free(history);
    exit(0);
    return 0; /* unreachable */
}

/* ---- public API ----------------------------------------------------------- */

int run_builtin(command_t *cmd, history_t *history)
{
    if (strcmp(cmd->argv[0], "cd") == 0)
        return builtin_cd(cmd);

    if (strcmp(cmd->argv[0], "exit") == 0)
        return builtin_exit(history);

    if (strcmp(cmd->argv[0], "history") == 0) {
        history_print(history);
        return 0;
    }

    return 1;
}
