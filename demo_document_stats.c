#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "collection.h"
#include "tokenizer.h"

int main(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s manifest.txt output.csv\n", argv[0]);
        return EXIT_FAILURE;
    }
    DocumentCollection collection;
    collection_init(&collection);
    DocumentStats *stats = NULL;
    size_t failed = 0;
    int status = EXIT_FAILURE;
    if (collection_load_manifest(&collection, argv[1], &failed) != 0) {
        fprintf(stderr, "Collection load was incomplete; skipped %zu files.\n", failed);
        goto cleanup;
    }
    if (collection.count > SIZE_MAX / sizeof(*stats)) {
        goto cleanup;
    }
    if (collection.count != 0) {
        stats = calloc(collection.count, sizeof(*stats));
        if (stats == NULL) {
            goto cleanup;
        }
    }

    size_t total_terms = 0;
    for (size_t i = 0; i < collection.count; i++) {
        const Document *doc = &collection.documents[i];
        TokenStats tokens;
        if (!analyzeFile(doc->filename, &tokens) || tokens.totalTerms < 0 ||
            tokens.uniqueTerms < 0 || tokens.uniqueTerms > tokens.totalTerms ||
            (uintmax_t)tokens.totalTerms > SIZE_MAX - total_terms) {
            fprintf(stderr, "Could not obtain valid statistics for %s\n", doc->filename);
            goto cleanup;
        }
        stats[i].total_terms = (size_t)tokens.totalTerms;
        stats[i].unique_terms = (size_t)tokens.uniqueTerms;
        total_terms += stats[i].total_terms;
        printf("Document %d | total terms = %zu | unique terms = %zu\n",
               doc->doc_id, stats[i].total_terms, stats[i].unique_terms);
    }
    if (collection_export_statistics(&collection, stats, collection.count,
                                     argv[2]) != 0) {
        fprintf(stderr, "Could not save %s\n", argv[2]);
        goto cleanup;
    }
    printf("Documents: %zu\nTotal terms: %zu\nSaved: %s\n",
           collection.count, total_terms, argv[2]);
    status = EXIT_SUCCESS;

cleanup:
    free(stats);
    collection_free(&collection);
    return status;
}
