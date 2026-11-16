#include "document.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[])
{
    Document doc = {0};

    if (argc != 2) {
        fprintf(stderr, "Usage: %s <text-file>\n", argv[0]);
        return EXIT_FAILURE;
    }

    if (document_load(&doc, argv[1], 0) != 0) {
        fprintf(stderr, "Failed to load document.\n");
        return EXIT_FAILURE;
    }

    printf("Document ID: %d\n", doc.doc_id);
    printf("File: %s\n", doc.filename);
    printf("Text:\n%s\n", doc.text);

    document_free(&doc);

    return EXIT_SUCCESS;
}