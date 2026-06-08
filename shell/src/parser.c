#include "parser.h"

#include <stdlib.h>
#include <string.h>

/* ---------- helpers -------------------------------------------------------- */

static command_t *command_new(void)
{
    command_t *cmd = calloc(1, sizeof(command_t));
    /* Start argv with capacity 8; will grow as words are added. */
    cmd->argv = malloc(8 * sizeof(char *));
    cmd->argv[0] = NULL;
    return cmd;
}

static void command_push_arg(command_t *cmd, char *word)
{
    /* Reallocate when needed; keep one slot for the NULL terminator. */
    if ((cmd->argc & 7) == 7) { /* every 8th push, double (+8) */
        size_t new_cap = (size_t)(cmd->argc + 9);
        cmd->argv = realloc(cmd->argv, new_cap * sizeof(char *));
    }
    cmd->argv[cmd->argc++] = word;
    cmd->argv[cmd->argc]   = NULL;
}

/* ---------- pipeline dynamic array ---------------------------------------- */

typedef struct {
    command_t **data;
    int         len;
    int         cap;
} cmd_vec_t;

static void cvec_init(cmd_vec_t *v)
{
    v->cap  = 4;
    v->len  = 0;
    v->data = malloc((size_t)v->cap * sizeof(command_t *));
}

static void cvec_push(cmd_vec_t *v, command_t *cmd)
{
    if (v->len == v->cap) {
        v->cap *= 2;
        v->data = realloc(v->data, (size_t)v->cap * sizeof(command_t *));
    }
    v->data[v->len++] = cmd;
}

/* ---------- public API ----------------------------------------------------- */

pipeline_t *parser_parse(token_t **tokens)
{
    cmd_vec_t cv;
    cvec_init(&cv);

    command_t *current = command_new();

    for (size_t i = 0; tokens[i]->type != TOKEN_EOF; i++) {
        token_t *tok = tokens[i];

        switch (tok->type) {

        case TOKEN_WORD:
            command_push_arg(current, tok->value);
            break;

        case TOKEN_PIPE:
            cvec_push(&cv, current);
            current = command_new();
            break;

        case TOKEN_REDIR_IN:
            /* Next token must be a word — the filename. */
            if (tokens[i + 1]->type == TOKEN_WORD) {
                i++;
                current->infile = tokens[i]->value;
            }
            break;

        case TOKEN_REDIR_OUT:
            if (tokens[i + 1]->type == TOKEN_WORD) {
                i++;
                current->outfile = tokens[i]->value;
                current->append  = 0;
            }
            break;

        case TOKEN_REDIR_APPEND:
            if (tokens[i + 1]->type == TOKEN_WORD) {
                i++;
                current->outfile = tokens[i]->value;
                current->append  = 1;
            }
            break;

        case TOKEN_BACKGROUND:
            current->background = 1;
            break;

        default:
            break;
        }
    }

    cvec_push(&cv, current);

    pipeline_t *pl  = malloc(sizeof(pipeline_t));
    pl->commands    = realloc(cv.data, (size_t)cv.len * sizeof(command_t *));
    pl->count       = cv.len;
    return pl;
}

void parser_free_pipeline(pipeline_t *pipeline)
{
    if (!pipeline)
        return;
    for (int i = 0; i < pipeline->count; i++) {
        command_t *cmd = pipeline->commands[i];
        /* Free only the argv array — the strings inside are owned by the lexer. */
        free(cmd->argv);
        free(cmd);
    }
    free(pipeline->commands);
    free(pipeline);
}
