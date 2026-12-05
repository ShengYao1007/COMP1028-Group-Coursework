#ifndef Query_h
#define Query_h

#include <stddef.h>
#include "inverted_index.h"

typedef struct {
    int doc_id;
    int *term_frequencies;
    size_t matched_terms;  // Matched query term count for this document.
} QueryMatch;

typedef struct {
    QueryMatch *matches;
    size_t count;          // Result row count.
    size_t term_count;     // Distinct query term count.
} QueryResults;

int query_collect(const InvertedIndex *index, const char *terms[],
                  size_t term_count, QueryResults *results);
void query_results_free(QueryResults *results);

#endif
