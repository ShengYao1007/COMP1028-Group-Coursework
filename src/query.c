#include "query.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

int query_collect(const InvertedIndex *index, const char *terms[],
                  size_t term_count, QueryResults *results)
{
    if (index == NULL || results == NULL ||
        (term_count != 0 && terms == NULL) ||
        term_count > SIZE_MAX / sizeof(int)) {
        return 1;
    }
    if (results->matches != NULL || results->count != 0 ||
        results->term_count != 0) {
        return 1;
    }
    for (size_t i = 0; i < term_count; i++) {
        if (terms[i] == NULL || terms[i][0] == '\0') {
            return 1;
        }
        for (size_t j = 0; j < i; j++) {
            if (strcmp(terms[i], terms[j]) == 0) {
                return 1;
            }
        }
    }

    QueryResults collected = {0};
    collected.term_count = term_count;
    size_t capacity = 0;

    for (size_t term = 0; term < term_count; term++) {
        size_t previous_rows = collected.count;
        const Posting *posting = index_lookup(index, terms[term]);

        while (posting != NULL) {
            size_t row = 0;
            while (row < previous_rows &&
                   collected.matches[row].doc_id != posting->doc_id) {
                row++;
            }

            if (row == previous_rows) {
                if (collected.count == capacity) {
                    if (capacity > SIZE_MAX / sizeof(QueryMatch) / 2) {
                        query_results_free(&collected);
                        return 1;
                    }
                    size_t next_capacity = capacity == 0 ? 8 : capacity * 2;
                    QueryMatch *larger = realloc(collected.matches,
                                                 next_capacity * sizeof *larger);
                    if (larger == NULL) {
                        query_results_free(&collected);
                        return 1;
                    }
                    collected.matches = larger;
                    capacity = next_capacity;
                }

                int *frequencies = calloc(term_count, sizeof *frequencies);
                if (frequencies == NULL) {
                    query_results_free(&collected);
                    return 1;
                }

                row = collected.count;
                collected.matches[row] = (QueryMatch){posting->doc_id, frequencies, 0};
                collected.count++;
            }

            collected.matches[row].term_frequencies[term] = posting->frequency;
            collected.matches[row].matched_terms++;
            posting = posting->next;
        }
    }

    *results = collected;
    return 0;
}

void query_results_free(QueryResults *results)
{
    if (results == NULL) {
        return;
    }
    for (size_t i = 0; i < results->count; i++) {
        free(results->matches[i].term_frequencies);
    }
    free(results->matches);
    *results = (QueryResults){0};
}
