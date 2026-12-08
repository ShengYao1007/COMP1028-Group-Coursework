#ifndef Report_h
#define Report_h

#include <stddef.h>
#include "collection.h"
#include "inverted_index.h"

typedef struct {
    size_t document_count;
    size_t total_terms;
    size_t unique_terms;
    size_t posting_count;
} CollectionStats;

// document_stats has document_count entries, indexed by document ID.
// Use both outputs only on success (return value 0).
int report_calculate_statistics(const InvertedIndex *index,
                                size_t document_count,
                                DocumentStats document_stats[],
                                CollectionStats *stats);

void report_print_statistics(const DocumentCollection *collection,
                             const DocumentStats document_stats[],
                             const CollectionStats *stats);

int report_save_statistics(const char *path, const CollectionStats *stats);

#endif
