#include "report.h"
#include <stdint.h>
#include <stdio.h>

int report_calculate_statistics(const InvertedIndex *index,
                                size_t document_count,
                                DocumentStats document_stats[],
                                CollectionStats *stats)
{
    if (index == NULL || stats == NULL ||
        (document_count != 0 && document_stats == NULL) ||
        index->term_count < 0 || index->posting_count < 0) {
        return 1;
    }

    for (size_t i = 0; i < document_count; i++) {
        document_stats[i] = (DocumentStats){0};
    }

    CollectionStats totals = {0};
    totals.document_count = document_count;
    totals.unique_terms = (size_t)index->term_count;
    totals.posting_count = (size_t)index->posting_count;

    for (const TermNode *term = index->terms; term != NULL; term = term->next) {
        for (const Posting *record = term->postings; record != NULL;
             record = record->next) {
            if (record->doc_id < 0 || (size_t)record->doc_id >= document_count ||
                record->frequency <= 0) {
                return 1;
            }

            size_t frequency = (size_t)record->frequency;
            if (frequency > SIZE_MAX - totals.total_terms) {
                return 1;
            }

            DocumentStats *document = &document_stats[record->doc_id];
            document->total_terms += frequency;
            document->unique_terms++;
            totals.total_terms += frequency;
        }
    }

    *stats = totals;
    return 0;
}

void report_print_statistics(const DocumentCollection *collection,
                             const DocumentStats document_stats[],
                             const CollectionStats *stats)
{
    if (collection == NULL || stats == NULL ||
        collection->count != stats->document_count ||
        (collection->count != 0 &&
         (collection->documents == NULL || document_stats == NULL))) {
        return;
    }

    printf("Documents: %zu | Total terms: %zu | Unique terms: %zu | Postings: %zu\n",
           stats->document_count, stats->total_terms, stats->unique_terms,
           stats->posting_count);

    for (size_t i = 0; i < collection->count; i++) {
        const Document *document = &collection->documents[i];
        const char *filename = document->filename;
        printf("Document %d | %s | Total terms: %zu | Unique terms: %zu\n",
               document->doc_id, filename != NULL ? filename : "(unnamed)",
               document_stats[i].total_terms, document_stats[i].unique_terms);
    }
}

int report_save_statistics(const char *path, const CollectionStats *stats)
{
    if (path == NULL || path[0] == '\0' || stats == NULL) {
        return 1;
    }

    FILE *output = fopen(path, "w");
    if (output == NULL) {
        return 1;
    }

    int written = fprintf(output,
        "metric,value\n"
        "document_count,%zu\n"
        "total_terms,%zu\n"
        "unique_terms,%zu\n"
        "posting_count,%zu\n",
        stats->document_count, stats->total_terms, stats->unique_terms,
        stats->posting_count);

    int close_status = fclose(output);
    return written < 0 || close_status == EOF;
}
