#ifndef DOCUMENT_H
#define DOCUMENT_H

typedef struct {
    int doc_id;
    char *filename;
    char *text;
} Document;

/* Load into a zero-initialized or freed Document. Return 0 on success.
 * The caller must free a loaded Document before loading into it again.
 * On failure, the Document is unchanged. filename stores the input path. */
int document_load(Document *doc, const char *path, int doc_id);

/* Release owned strings. Safe for zero-initialized or already freed objects. */
void document_free(Document *doc);

#endif
