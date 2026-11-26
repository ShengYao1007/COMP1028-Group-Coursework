#include "document.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Return an owned string on success, or NULL on failure. */
static char *read_text(const char *path)
{
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        perror(path);
        return NULL;
    }

    size_t capacity = 1024;
    size_t length = 0;
    char *text = malloc(capacity);

    if (text == NULL) {
        fclose(file);
        return NULL;
    }

    int ch;

    while ((ch = fgetc(file)) != EOF) {
        if (ch == '\0') {
            fprintf(stderr, "Not a plain-text document: %s\n", path);
            free(text);
            fclose(file);
            return NULL;
        }
        /* Reserve one byte for the string terminator. */
        if (length == capacity - 1) {
            if (capacity > (size_t)-1 / 2) {
                free(text);
                fclose(file);
                return NULL;
            }

            char *larger = realloc(text, capacity * 2);

            if (larger == NULL) {
                free(text);
                fclose(file);
                return NULL;
            }

            text = larger;
            capacity *= 2;
        }

        text[length] = (char)ch;
        length++;
    }

    if (ferror(file)) {
        fprintf(stderr, "Could not read document: %s\n", path);
        free(text);
        fclose(file);
        return NULL;
    }

    text[length] = '\0';

    if (fclose(file) == EOF) {
        free(text);
        return NULL;
    }

    return text;
}

int document_load(Document *doc, const char *path, int doc_id)
{
    if (doc == NULL || path == NULL || path[0] == '\0' || doc_id < 0) {
        return 1;
    }
    /* A loaded object must be freed before reuse. */
    if (doc->filename != NULL || doc->text != NULL) {
        return 1;
    }

    char *text = read_text(path);
    if (text == NULL) {
        return 1;
    }

    char *filename = malloc(strlen(path) + 1);
    if (filename == NULL) {
        free(text);
        return 1;
    }

    strcpy(filename, path);

    doc->doc_id = doc_id;
    doc->filename = filename;
    doc->text = text;

    return 0;
}

void document_free(Document *doc)
{
    if (doc == NULL) {
        return;
    }

    free(doc->filename);
    free(doc->text);

    doc->filename = NULL;
    doc->text = NULL;
    doc->doc_id = -1;
}
