#ifndef REPORT_H
#define REPORT_H

#include <stddef.h>
#include <stdio.h>

typedef struct {
    size_t document_count;
    size_t total_terms;
    size_t unique_terms;
    size_t posting_count;
} CollectionStats;

/* Write CSV to an open stream. Return 0 on success, 1 on failure.
   The caller owns the stream and handles flushing or closing it. */
int report_write_statistics(FILE *output, const CollectionStats *stats);

/* Overwrite the output file. Return 0 on success, 1 on failure.
   A write failure may leave an incomplete file. */
int report_save_statistics(const char *path, const CollectionStats *stats);

#endif
