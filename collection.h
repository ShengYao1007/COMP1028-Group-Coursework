#ifndef DOCUMENT_COLLECTION_H
#define DOCUMENT_COLLECTION_H

#include "document.h"
#include <stddef.h>

typedef struct {
    Document *documents;
    size_t count;
    size_t capacity;
} DocumentCollection;

typedef struct {
    size_t total_terms;
    size_t unique_terms;
} DocumentStats;

/* Statistics follow collection->documents order. Return 0 on success.
 * Validate before opening the file; write failures may leave partial output. */
int collection_export_statistics(const DocumentCollection *collection,
                                 const DocumentStats *stats, size_t count,
                                 const char *path);

/* Proposed export interface; adapt B's actual result type at integration. */
typedef struct {
    int doc_id;
    double score;
    size_t matched_terms;
} DocumentResult;

/* Initialize once before use. Do not reinitialize a live collection. */
void collection_init(DocumentCollection *collection);

/* Append a document. IDs are contiguous from 0. Exact duplicate paths fail.
 * Return 0 on success, nonzero on failure; failure preserves existing data.
 * Adding documents after indexing requires rebuilding the index. */
int collection_add(DocumentCollection *collection, const char *path);

/* Each nonblank line is a path relative to the MANIFEST'S directory, or an
 * absolute path. Accept LF/CRLF and an optional UTF-8 BOM. Failed entries are
 * skipped. Existing documents are retained.
 * Return 0 for full success, 1 for skipped entries, -1 for manifest failure.
 * Do not load manifests directly into an already indexed collection. */
int collection_load_manifest(DocumentCollection *collection,
                             const char *manifest_path, size_t *failed);

/* Borrowed pointers remain valid only until the collection changes or frees. */
/* D reads doc_id/text through this interface. Do not modify or free the text. */
const Document *collection_get(const DocumentCollection *collection, int doc_id);
const char *collection_filename(const DocumentCollection *collection, int doc_id);

/* Overwrite the named output file. Return 0 on success, nonzero on failure.
 * Exports inventory bytes, not token counts. Text statistics come from D. */
int collection_export_csv(const DocumentCollection *collection, const char *path);

/* Preserve B's supplied order; this function does not score or sort results.
 * Validate IDs before opening output. A zero count exports only the header. */
int results_export_csv(const DocumentCollection *collection,
                       const DocumentResult *results, size_t count,
                       const char *path);

/* Free texts, paths, and the array. Invalidates all borrowed pointers. */
void collection_free(DocumentCollection *collection);

#endif
