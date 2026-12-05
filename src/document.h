#ifndef Document_h
#define Document_h

typedef struct {
    int doc_id;
    char *filename;
    char *text;
} Document;

int document_load(Document *doc, const char *path, int doc_id);

void document_free(Document *doc);

#endif
