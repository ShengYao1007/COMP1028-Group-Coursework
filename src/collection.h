#ifndef Collection_h
#define Collection_h

#include "document.h"
#include <stddef.h>

typedef struct {
    Document *documents;
    size_t count;
    size_t capacity;
} DocumentCollection;

void collection_init(DocumentCollection *collection);
int collection_add(DocumentCollection *collection, const char *path);
int collection_load_manifest(DocumentCollection *collection,
                             const char *manifest_path, size_t *failed);
const Document *collection_get(const DocumentCollection *collection, int doc_id);
const char *collection_filename(const DocumentCollection *collection, int doc_id);
void collection_free(DocumentCollection *collection);

typedef struct {
    size_t total_terms;
    size_t unique_terms;
} DocumentStats;

typedef struct {
    int doc_id;
    double score;
    size_t matched_terms;
} DocumentResult;

int collection_export_statistics(const DocumentCollection *collection,
                                 const DocumentStats *stats, size_t count,
                                 const char *path);
int collection_export_csv(const DocumentCollection *collection, const char *path);
int results_export_csv(const DocumentCollection *collection,
                       const DocumentResult *results, size_t count,
                       const char *path);

#endif
