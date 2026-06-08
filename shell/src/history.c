#include "history.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void history_init(history_t *h)
{
    memset(h->entries, 0, sizeof(h->entries));
    h->head  = 0;
    h->count = 0;
}

void history_add(history_t *h, const char *line)
{
    if (h->count < HISTORY_MAX) {
        int slot = (h->head + h->count) % HISTORY_MAX;
        h->entries[slot] = strdup(line);
        h->count++;
    } else {
        /* Buffer full: overwrite the oldest entry at head. */
        free(h->entries[h->head]);
        h->entries[h->head] = strdup(line);
        h->head = (h->head + 1) % HISTORY_MAX;
    }
}

void history_print(const history_t *h)
{
    for (int i = 0; i < h->count; i++) {
        int slot = (h->head + i) % HISTORY_MAX;
        printf("  %d  %s\n", i + 1, h->entries[slot]);
    }
}

void history_free(history_t *h)
{
    for (int i = 0; i < HISTORY_MAX; i++) {
        free(h->entries[i]);
        h->entries[i] = NULL;
    }
    h->head  = 0;
    h->count = 0;
}
