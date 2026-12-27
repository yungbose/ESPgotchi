/* Which parts of a big artwork file are kept in memory. The storage chip is too slow to play moves from, and they no longer
 * all fit: pages of the file come and go by how much each group of pictures is needed. */
#pragma once
#include "pack.h"

#define KEEP_PAGE 32768u
#define KEEP_GROUPS 40
typedef struct keep keep_t;
size_t keep_size(uint32_t file_size, int pages);        /* the books, not the pages themselves */
/* pages: how many pages of memory there are. */
keep_t *keep_init(void *books, uint8_t *memory, int pages, const pak_t *file);
/* Serialise rank, ready, next and put with one short lock. Release it between next and put, while
 * filling the page. Readers need no lock and may run concurrently with all four. */
/* A group is every picture whose name starts with prefix. Smaller ranks come first. INT_MAX tracks readiness
 * without requesting a fetch. Call again to change a rank. False if no such picture or no room to remember it. */
bool keep_rank(keep_t *k, const char *prefix, int rank);
bool keep_ready(const keep_t *k, const char *prefix);   /* every byte of it is here */
/* For one background task: false if all that fits is here or a reader is still copying the page to be reused.
 * On success the old contents are out of use immediately. Call keep_put() when the new ones are in place
 * (or with ok false if reading failed). */
bool keep_next(keep_t *k, uint32_t *file_off, uint32_t *n, uint8_t **to);
void keep_put(keep_t *k, bool ok);
/* From any task, at the same time as the above: copies out and returns true, or returns false if it is not all here. */
bool keep_read(keep_t *k, uint32_t off, void *dst, uint32_t n);
