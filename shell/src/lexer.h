#ifndef LEXER_H
#define LEXER_H

typedef enum {
    TOKEN_WORD,          /* a command name or argument */
    TOKEN_PIPE,          /* | */
    TOKEN_REDIR_IN,      /* < */
    TOKEN_REDIR_OUT,     /* > */
    TOKEN_REDIR_APPEND,  /* >> */
    TOKEN_BACKGROUND,    /* & at end of input */
    TOKEN_EOF            /* sentinel; value is NULL */
} token_type_t;

typedef struct {
    token_type_t  type;
    char         *value; /* heap-allocated string; caller owns and must free */
} token_t;

/* Returns a heap-allocated, TOKEN_EOF-terminated array of token_t pointers.
   The input string is never modified. */
token_t **lexer_tokenize(const char *input);

/* Frees every token_t and its value, then frees the array itself. */
void lexer_free_tokens(token_t **tokens);

#endif /* LEXER_H */
