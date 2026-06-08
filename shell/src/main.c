#include "lexer.h"
#include "parser.h"
#include "executor.h"
#include "history.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>

#define BUF_SIZE 4096

/* Reap any background children that have already exited. */
static void reap_background(void)
{
    int status;
    while (waitpid(-1, &status, WNOHANG) > 0)
        ;
}

int main(void)
{
    history_t history;
    history_init(&history);

    char buf[BUF_SIZE];

    while (1) {
        reap_background();

        fprintf(stderr, "streamline$ ");

        if (fgets(buf, sizeof(buf), stdin) == NULL) {
            /* EOF or Ctrl-D. */
            break;
        }

        /* Strip trailing newline. */
        buf[strcspn(buf, "\n")] = '\0';

        if (buf[0] == '\0')
            continue;

        history_add(&history, buf);

        token_t    **tokens  = lexer_tokenize(buf);
        pipeline_t  *pipeline = parser_parse(tokens);

        executor_run(pipeline, &history);

        parser_free_pipeline(pipeline);
        lexer_free_tokens(tokens);
    }

    history_free(&history);
    printf("\n");
    return 0;
}
