#include "collection.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <manifest-file>\n", argv[0]);
        return EXIT_FAILURE;
    }

    DocumentCollection collection;
    collection_init(&collection);
    size_t failed;
    int status = collection_load_manifest(&collection, argv[1], &failed);
    if (status < 0) {
        fprintf(stderr, "Could not load manifest.\n");
        collection_free(&collection);
        return EXIT_FAILURE;
    }

    printf("Loaded: %zu | Failed: %zu\n", collection.count, failed);
    for (size_t i = 0; i < collection.count; i++) {
        const Document *doc = collection_get(&collection, (int)i);
        printf("ID: %d | File: %s | Text bytes: %zu\n",
               doc->doc_id, doc->filename, strlen(doc->text));
    }

    const char *first = collection_filename(&collection, 0);
    if (first != NULL) {
        printf("Lookup ID 0: %s\n", first);
    }
    int export_status = collection_export_csv(&collection, "documents.csv");
    puts(export_status == 0 ? "Saved: documents.csv" : "Export failed.");

    collection_free(&collection);
    return status == 0 && export_status == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
