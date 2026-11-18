#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "query.h"

void print_term_matches(const InvertedIndex *index, const char *term)
{
    const Posting *match = index_lookup(index, term);

    if (match == NULL) {
        printf("No match for %s\n", term);
        return;
    }

    while (match != NULL) {
        printf("Document %d: %d occurrence(s)\n",
               match->doc_id, match->frequency);
        match = match->next;
    }
}
void print_query_matches(const InvertedIndex *index,
                         const char *terms[],
                         size_t term_count)
{
    for (size_t i = 0; i < term_count; i++) {
        printf("\nQuery term: %s\n", terms[i]);
        print_term_matches(index, terms[i]);
    }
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

int query_collect(const InvertedIndex *index, const char *terms[],
                  size_t term_count, QueryResults *results)
{
    QueryResults collected = {0};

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

    collected.term_count = term_count;
    for (size_t term = 0; term < term_count; term++) {
        const Posting *posting = index_lookup(index, terms[term]);

        while (posting != NULL) {
            size_t row = 0;
            while (row < collected.count &&
                   collected.matches[row].doc_id != posting->doc_id) {
                row++;
            }

            if (row == collected.count) {
                if (collected.count >= SIZE_MAX / sizeof(QueryMatch)) {
                    query_results_free(&collected);
                    return 1;
                }
                QueryMatch *grown = realloc(collected.matches,
                    (collected.count + 1) * sizeof(QueryMatch));
                if (grown == NULL) {
                    query_results_free(&collected);
                    return 1;
                }
                collected.matches = grown;
                int *frequencies = calloc(term_count, sizeof(int));
                if (frequencies == NULL) {
                    query_results_free(&collected);
                    return 1;
                }
                collected.matches[row] = (QueryMatch){
                    posting->doc_id, frequencies, 0
                };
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
