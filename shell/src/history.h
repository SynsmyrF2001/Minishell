#ifndef HISTORY_H
#define HISTORY_H

#define HISTORY_MAX 100

typedef struct {
    char *entries[HISTORY_MAX]; /* circular buffer of heap-allocated strings */
    int   head;                 /* index of the oldest entry */
    int   count;                /* number of entries currently stored */
} history_t;

void history_init(history_t *h);
void history_add(history_t *h, const char *line);
void history_print(const history_t *h);
void history_free(history_t *h);

#endif /* HISTORY_H */
