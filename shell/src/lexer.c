#include "lexer.h"

#include <stdlib.h>
#include <string.h>
#include <ctype.h>

typedef struct {
    token_t **data;
    size_t    len;
    size_t    cap;
} token_vec_t;

static void vec_init(token_vec_t *v)
{
    v->cap  = 16;
    v->len  = 0;
    v->data = malloc(v->cap * sizeof(token_t *));
}

static void vec_push(token_vec_t *v, token_t *t)
{
    if (v->len == v->cap) {
        v->cap *= 2;
        v->data = realloc(v->data, v->cap * sizeof(token_t *));
    }
    v->data[v->len++] = t;
}

static token_t *make_token(token_type_t type, const char *value, size_t len)
{
    token_t *t = malloc(sizeof(token_t));
    t->type = type;
    if (value != NULL && len > 0) {
        t->value = malloc(len + 1);
        memcpy(t->value, value, len);
        t->value[len] = '\0';
    } else {
        t->value = NULL;
    }
    return t;
}

token_t **lexer_tokenize(const char *input)
{
    token_vec_t v;
    vec_init(&v);

    const char *p = input;

    while (*p != '\0') {
        if (isspace((unsigned char)*p)) {
            p++;
            continue;
        }

        /* Quoted string. */
        if (*p == '\'' || *p == '"') {
            char quote = *p++;
            const char *start = p;
            while (*p != '\0' && *p != quote)
                p++;
            vec_push(&v, make_token(TOKEN_WORD, start, (size_t)(p - start)));
            if (*p == quote)
                p++;
            continue;
        }

        /* >> must be tested before > to avoid consuming only the first >. */
        if (p[0] == '>' && p[1] == '>') {
            vec_push(&v, make_token(TOKEN_REDIR_APPEND, NULL, 0));
            p += 2;
            continue;
        }

        if (*p == '>') {
            vec_push(&v, make_token(TOKEN_REDIR_OUT, NULL, 0));
            p++;
            continue;
        }

        if (*p == '<') {
            vec_push(&v, make_token(TOKEN_REDIR_IN, NULL, 0));
            p++;
            continue;
        }

        if (*p == '|') {
            vec_push(&v, make_token(TOKEN_PIPE, NULL, 0));
            p++;
            continue;
        }

        if (*p == '&') {
            vec_push(&v, make_token(TOKEN_BACKGROUND, NULL, 0));
            p++;
            continue;
        }

        /* Regular word: any run of non-special, non-whitespace characters. */
        const char *start = p;
        while (*p != '\0' && !isspace((unsigned char)*p) &&
               *p != '|' && *p != '<' && *p != '>' &&
               *p != '&' && *p != '\'' && *p != '"')
            p++;
        vec_push(&v, make_token(TOKEN_WORD, start, (size_t)(p - start)));
    }

    vec_push(&v, make_token(TOKEN_EOF, NULL, 0));

    token_t **result = realloc(v.data, v.len * sizeof(token_t *));
    return result;
}

void lexer_free_tokens(token_t **tokens)
{
    if (!tokens)
        return;
    /* Walk until we have freed the EOF sentinel (inclusive). */
    size_t i = 0;
    while (1) {
        token_type_t type = tokens[i]->type;
        free(tokens[i]->value);
        free(tokens[i]);
        if (type == TOKEN_EOF)
            break;
        i++;
    }
    free(tokens);
}
