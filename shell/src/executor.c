#include "executor.h"
#include "builtins.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <errno.h>

/* Apply file-level I/O redirections for a command inside a child process.
   Called after pipe dup2 so file redirections override pipe wiring. */
static void apply_redirections(command_t *cmd)
{
    if (cmd->infile) {
        int fd = open(cmd->infile, O_RDONLY);
        if (fd < 0) {
            perror(cmd->infile);
            _exit(1);
        }
        dup2(fd, STDIN_FILENO);
        close(fd);
    }

    if (cmd->outfile) {
        int flags = O_WRONLY | O_CREAT | (cmd->append ? O_APPEND : O_TRUNC);
        int fd = open(cmd->outfile, flags, 0644);
        if (fd < 0) {
            perror(cmd->outfile);
            _exit(1);
        }
        dup2(fd, STDOUT_FILENO);
        close(fd);
    }
}

/* Close both ends of every pipe in the array. */
static void close_all_pipes(int (*pipes)[2], int n_pipes)
{
    for (int i = 0; i < n_pipes; i++) {
        close(pipes[i][0]);
        close(pipes[i][1]);
    }
}

/* Run a single command (no pipe). */
static int run_single(command_t *cmd, history_t *history)
{
    if (cmd->argc == 0)
        return 0;

    /* Built-ins run in the parent process. */
    if (is_builtin(cmd->argv[0]))
        return run_builtin(cmd, history);

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {
        /* Child. */
        apply_redirections(cmd);
        execvp(cmd->argv[0], cmd->argv);
        perror(cmd->argv[0]);
        _exit(127);
    }

    /* Parent. */
    if (cmd->background) {
        printf("[%d]\n", pid);
        fflush(stdout);
        return 0;
    }

    int status = 0;
    waitpid(pid, &status, 0);
    return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}

/* Run a pipeline of N >= 2 commands connected with pipes. */
static int run_pipeline(pipeline_t *pl)
{
    int n        = pl->count;
    int n_pipes  = n - 1;

    /* Allocate all pipes before forking any child. */
    int (*pipes)[2] = malloc((size_t)n_pipes * sizeof(*pipes));
    for (int i = 0; i < n_pipes; i++) {
        if (pipe(pipes[i]) < 0) {
            perror("pipe");
            free(pipes);
            return 1;
        }
    }

    pid_t *pids = malloc((size_t)n * sizeof(pid_t));

    for (int i = 0; i < n; i++) {
        command_t *cmd = pl->commands[i];

        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            /* Close pipes still open in parent, reap already-forked children. */
            close_all_pipes(pipes, n_pipes);
            for (int j = 0; j < i; j++)
                waitpid(pids[j], NULL, 0);
            free(pids);
            free(pipes);
            return 1;
        }

        if (pid == 0) {
            /* Child: wire pipes. */
            if (i > 0)
                dup2(pipes[i - 1][0], STDIN_FILENO);
            if (i < n - 1)
                dup2(pipes[i][1], STDOUT_FILENO);

            /* Close every pipe fd — both ends of every pipe. */
            close_all_pipes(pipes, n_pipes);

            /* File redirections override pipe wiring. */
            apply_redirections(cmd);

            if (cmd->argc == 0)
                _exit(0);

            execvp(cmd->argv[0], cmd->argv);
            perror(cmd->argv[0]);
            _exit(127);
        }

        pids[i] = pid;
    }

    /* Parent: close all pipe fds before waiting. */
    close_all_pipes(pipes, n_pipes);
    free(pipes);

    /* Reap all children. */
    int last_status = 0;
    for (int i = 0; i < n; i++) {
        int status = 0;
        waitpid(pids[i], &status, 0);
        if (i == n - 1)
            last_status = WIFEXITED(status) ? WEXITSTATUS(status) : 1;
    }

    free(pids);
    return last_status;
}

int executor_run(pipeline_t *pipeline, history_t *history)
{
    if (pipeline->count == 0)
        return 0;

    if (pipeline->count == 1)
        return run_single(pipeline->commands[0], history);

    return run_pipeline(pipeline);
}
