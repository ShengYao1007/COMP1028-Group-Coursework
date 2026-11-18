#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "query.h"

int main(int argc, char *argv[])
{
    if (argc < 2) {
        fprintf(stderr, "Usage: %s solar energy\n", argv[0]);
        return EXIT_FAILURE;
    }

    const char **terms = malloc((size_t)(argc - 1) * sizeof(*terms));
    if (terms == NULL) {
        return EXIT_FAILURE;
    }
    size_t term_count = 0;
    for (int i = 1; i < argc; i++) {
        size_t j = 0;
        while (j < term_count && strcmp(terms[j], argv[i]) != 0) {
            j++;
        }
        if (j == term_count && argv[i][0] != '\0') {
            terms[term_count++] = argv[i];
        }
    }

    InvertedIndex index = {0};
    QueryResults results = {0};
    const char *words[] = {"solar", "energy", "solar", "wind", "energy"};
    const int doc_ids[] = {1, 1, 1, 2, 2};
    int status = EXIT_FAILURE;

    for (size_t i = 0; i < 5; i++) {
        if (!index_add(&index, words[i], doc_ids[i])) {
            fprintf(stderr, "Failed to build the example index.\n");
            goto cleanup;
        }
    }
    if (query_collect(&index, terms, term_count, &results) != 0) {
        fprintf(stderr, "Query failed.\n");
        goto cleanup;
    }

    if (results.count == 0) {
        puts("No matching documents.");
    }
    for (size_t i = 0; i < results.count; i++) {
        const QueryMatch *match = &results.matches[i];
        printf("Document %d | matched terms = %zu", match->doc_id,
               match->matched_terms);
        for (size_t j = 0; j < term_count; j++) {
            printf(" | %s = %d", terms[j], match->term_frequencies[j]);
        }
        putchar('\n');
    }
    status = EXIT_SUCCESS;

cleanup:
    query_results_free(&results);
    index_free(&index);
    free(terms);
    return status;
}
