#ifndef QUERY_H
#define QUERY_H

#include <stddef.h>
#include "inverted_index.h"

typedef struct {
    int doc_id;
    int *term_frequencies;
    size_t matched_terms;
} QueryMatch;

typedef struct {
    QueryMatch *matches;
    size_t count;
    size_t term_count;
} QueryResults;

void print_term_matches(const InvertedIndex *index, const char *term);
void print_query_matches(const InvertedIndex *index,
                         const char *terms[], size_t term_count);

/* Supply normalized, distinct, nonempty terms and an empty results object.
   Returns 0 on success, including no matches, or 1 on failure.
   Frequency columns follow the input term order. */
int query_collect(const InvertedIndex *index, const char *terms[],
                  size_t term_count, QueryResults *results);
void query_results_free(QueryResults *results);

#endif
