#ifndef PARSER_H
#define PARSER_H

#include "lexer.h"

typedef struct {
    char **argv;       /* null-terminated argument array; argv[0] is the command name */
    int    argc;       /* number of arguments, not counting the null terminator */
    char  *infile;     /* input redirection path, NULL if none */
    char  *outfile;    /* output redirection path, NULL if none */
    int    append;     /* 1 if >> redirection, 0 if > */
    int    background; /* 1 if command should run in background (&), 0 otherwise */
} command_t;

typedef struct {
    command_t **commands; /* array of command pointers — one per pipe segment */
    int         count;    /* number of commands in the pipeline */
} pipeline_t;

/* Parses a token array into a pipeline.  argv entries point into token values
   and must not be freed here — lexer_free_tokens owns them. */
pipeline_t *parser_parse(token_t **tokens);

/* Frees argv arrays, command_t structs, commands array, and pipeline_t.
   Does NOT free the strings inside argv. */
void parser_free_pipeline(pipeline_t *pipeline);

#endif /* PARSER_H */
