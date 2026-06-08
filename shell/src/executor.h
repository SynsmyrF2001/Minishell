#ifndef EXECUTOR_H
#define EXECUTOR_H

#include "parser.h"
#include "history.h"

/* Runs the pipeline and returns the exit status of the last command. */
int executor_run(pipeline_t *pipeline, history_t *history);

#endif /* EXECUTOR_H */
