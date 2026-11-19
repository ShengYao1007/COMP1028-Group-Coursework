#include "collection.h"
#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void collection_init(DocumentCollection *collection)
{
    if (collection != NULL) {
        collection->documents = NULL;
        collection->count = 0;
        collection->capacity = 0;
    }
}

int collection_add(DocumentCollection *collection, const char *path)
{
    if (collection == NULL || path == NULL || path[0] == '\0' ||
        collection->count > INT_MAX) {
        return 1;
    }

    for (size_t i = 0; i < collection->count; i++) {
        if (strcmp(collection->documents[i].filename, path) == 0) {
            return 1;
        }
    }

    Document document = {0};
    if (document_load(&document, path, (int)collection->count) != 0) {
        return 1;
    }

    if (collection->count == collection->capacity) {
        size_t next = collection->capacity == 0 ? 8 : collection->capacity;
        if (collection->capacity != 0) {
            if (next > (size_t)-1 / 2) {
                document_free(&document);
                return 1;
            }
            next *= 2;
        }
        if (next > (size_t)-1 / sizeof *collection->documents) {
            document_free(&document);
            return 1;
        }
        Document *larger = realloc(collection->documents,
                                   next * sizeof *larger);
        if (larger == NULL) {
            document_free(&document);
            return 1;
        }
        collection->documents = larger;
        collection->capacity = next;
    }

    collection->documents[collection->count] = document;
    collection->count++;
    return 0;
}

/* Resolve a manifest entry without changing the terminal's directory. */
static char *entry_path(const char *manifest_path, const char *entry)
{
    const char *slash = strrchr(manifest_path, '/');
    const char *backslash = strrchr(manifest_path, '\\');
    if (backslash != NULL && (slash == NULL || backslash > slash)) {
        slash = backslash;
    }

    int absolute = entry[0] == '/' || entry[0] == '\\' ||
                   (isalpha((unsigned char)entry[0]) && entry[1] == ':');
    size_t prefix = absolute || slash == NULL ? 0 : (size_t)(slash - manifest_path + 1);
    size_t length = strlen(entry);
    if (length == (size_t)-1 || prefix > (size_t)-1 - length - 1) {
        return NULL;
    }

    char *path = malloc(prefix + length + 1);
    if (path != NULL) {
        memcpy(path, manifest_path, prefix);
        memcpy(path + prefix, entry, length + 1);
    }
    return path;
}

int collection_load_manifest(DocumentCollection *collection,
                             const char *manifest_path, size_t *failed)
{
    if (failed != NULL) {
        *failed = 0;
    }
    if (collection == NULL || manifest_path == NULL) {
        return -1;
    }

    Document manifest = {0};
    if (document_load(&manifest, manifest_path, 0) != 0) {
        return -1;
    }

    size_t failures = 0;
    char *line = manifest.text;
    if (strncmp(line, "\xEF\xBB\xBF", 3) == 0) {
        line += 3;
    }
    while (*line != '\0') {
        char *end = strchr(line, '\n');
        char *next = end == NULL ? NULL : end + 1;
        if (end != NULL) {
            *end = '\0';
        }
        size_t length = strlen(line);
        if (length != 0 && line[length - 1] == '\r') {
            line[length - 1] = '\0';
        }
        const char *nonblank = line;
        while (isspace((unsigned char)*nonblank)) {
            nonblank++;
        }
        if (*nonblank != '\0') {
            char *path = entry_path(manifest_path, line);
            if (path == NULL) {
                document_free(&manifest);
                if (failed != NULL) {
                    *failed = failures;
                }
                return -1;
            }
            if (collection_add(collection, path) != 0) {
                fprintf(stderr, "Skipped document: %s\n", path);
                failures++;
            }
            free(path);
        }
        if (next == NULL) {
            break;
        }
        line = next;
    }

    document_free(&manifest);
    if (failed != NULL) {
        *failed = failures;
    }
    return failures == 0 ? 0 : 1;
}

const Document *collection_get(const DocumentCollection *collection, int doc_id)
{
    if (collection == NULL || doc_id < 0 ||
        (size_t)doc_id >= collection->count) {
        return NULL;
    }
    return &collection->documents[doc_id];
}

const char *collection_filename(const DocumentCollection *collection, int doc_id)
{
    const Document *document = collection_get(collection, doc_id);
    return document == NULL ? NULL : document->filename;
}

/* Quote CSV strings and escape embedded double quotes. */
static int csv_string(FILE *file, const char *text)
{
    if (fputc('"', file) == EOF) {
        return 1;
    }
    for (; *text != '\0'; text++) {
        if (*text == '"' && fputc('"', file) == EOF) {
            return 1;
        }
        if (fputc((unsigned char)*text, file) == EOF) {
            return 1;
        }
    }
    return fputc('"', file) == EOF;
}

int collection_export_statistics(const DocumentCollection *collection,
                                 const DocumentStats *stats, size_t count,
                                 const char *path)
{
    if (collection == NULL || path == NULL || path[0] == '\0' ||
        count != collection->count || (count != 0 && stats == NULL)) {
        return 1;
    }
    for (size_t i = 0; i < count; i++) {
        if (stats[i].unique_terms > stats[i].total_terms) {
            return 1;
        }
    }
    FILE *file = fopen(path, "w");
    if (file == NULL) {
        return 1;
    }
    int error = fprintf(file, "doc_id,filename,total_terms,unique_terms\n") < 0;
    for (size_t i = 0; !error && i < count; i++) {
        const Document *doc = &collection->documents[i];
        error = fprintf(file, "%d,", doc->doc_id) < 0 ||
                csv_string(file, doc->filename) ||
                fprintf(file, ",%zu,%zu\n", stats[i].total_terms,
                        stats[i].unique_terms) < 0;
    }
    if (fclose(file) == EOF) {
        error = 1;
    }
    return error;
}

int collection_export_csv(const DocumentCollection *collection, const char *path)
{
    if (collection == NULL || path == NULL) {
        return 1;
    }
    FILE *file = fopen(path, "w");
    if (file == NULL) {
        perror(path);
        return 1;
    }
    int error = fprintf(file, "doc_id,filename,text_bytes\n") < 0;
    for (size_t i = 0; !error && i < collection->count; i++) {
        const Document *doc = &collection->documents[i];
        error = fprintf(file, "%d,", doc->doc_id) < 0 ||
                csv_string(file, doc->filename) ||
                fprintf(file, ",%zu\n", strlen(doc->text)) < 0;
    }
    if (fclose(file) == EOF) {
        error = 1;
    }
    return error;
}

int results_export_csv(const DocumentCollection *collection,
                       const DocumentResult *results, size_t count,
                       const char *path)
{
    if (collection == NULL || path == NULL || (count != 0 && results == NULL)) {
        return 1;
    }
    for (size_t i = 0; i < count; i++) {
        if (collection_get(collection, results[i].doc_id) == NULL ||
            !isfinite(results[i].score)) {
            return 1;
        }
    }
    FILE *file = fopen(path, "w");
    if (file == NULL) {
        perror(path);
        return 1;
    }
    int error = fprintf(file, "rank,doc_id,filename,score,matched_terms\n") < 0;
    for (size_t i = 0; !error && i < count; i++) {
        error = fprintf(file, "%zu,%d,", i + 1, results[i].doc_id) < 0 ||
                csv_string(file, collection_filename(collection, results[i].doc_id)) ||
                fprintf(file, ",%.17g,%zu\n", results[i].score,
                        results[i].matched_terms) < 0;
    }
    if (fclose(file) == EOF) {
        error = 1;
    }
    return error;
}

void collection_free(DocumentCollection *collection)
{
    if (collection == NULL) {
        return;
    }
    for (size_t i = 0; i < collection->count; i++) {
        document_free(&collection->documents[i]);
    }
    free(collection->documents);
    collection_init(collection);
}
