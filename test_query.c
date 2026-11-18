#include <stdio.h>
#include <stdlib.h>
#include "query.h"

int main(void)
{
    InvertedIndex index = {0};
    const char *words[] = {"solar", "energy", "solar", "wind", "energy"};
    const int doc_ids[] = {1, 1, 1, 2, 2};
    const char *terms[] = {"solar", "energy", "ocean"};

    for (size_t i = 0; i < 5; i++) {
        if (!index_add(&index, words[i], doc_ids[i])) {
            fprintf(stderr, "Failed to build the test index.\n");
            index_free(&index);
            return EXIT_FAILURE;
        }
    }

    print_query_matches(&index, terms, 3);
    QueryResults results = {0};
    if (query_collect(&index, terms, 3, &results) != 0) {
        fprintf(stderr, "Failed to collect query results.\n");
        index_free(&index);
        return EXIT_FAILURE;
    }

    printf("\nCollected results (solar, energy, ocean):\n");
    for (size_t i = 0; i < results.count; i++) {
        const QueryMatch *match = &results.matches[i];
        printf("Document %d: [%d, %d, %d], matched terms = %zu\n",
               match->doc_id, match->term_frequencies[0],
               match->term_frequencies[1], match->term_frequencies[2],
               match->matched_terms);
    }
    int correct = results.count == 2 &&
        results.matches[0].doc_id == 1 &&
        results.matches[0].term_frequencies[0] == 2 &&
        results.matches[0].term_frequencies[1] == 1 &&
        results.matches[0].term_frequencies[2] == 0 &&
        results.matches[0].matched_terms == 2 &&
        results.matches[1].doc_id == 2 &&
        results.matches[1].term_frequencies[0] == 0 &&
        results.matches[1].term_frequencies[1] == 1 &&
        results.matches[1].term_frequencies[2] == 0 &&
        results.matches[1].matched_terms == 1;
    query_results_free(&results);
    index_free(&index);
    return correct ? EXIT_SUCCESS : EXIT_FAILURE;
}
