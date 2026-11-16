#include "collection.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void write_fixture(const char *path, const char *text)
{
    FILE *file = fopen(path, "w");
    assert(file != NULL);
    assert(fputs(text, file) >= 0);
    assert(fclose(file) == 0);
}

/* Run in an isolated test directory, not in the dataset directory. */
int main(void)
{
    write_fixture("empty.txt", "");
    write_fixture("a,\"b.txt", "Energy energy.\n");
    FILE *long_file = fopen("long.txt", "w");
    assert(long_file != NULL);
    for (int i = 0; i < 10000; i++) {
        assert(fputc('x', long_file) != EOF);
    }
    assert(fclose(long_file) == 0);

    DocumentCollection collection;
    collection_init(&collection);
    assert(collection_get(&collection, 0) == NULL);
    assert(collection_add(&collection, "empty.txt") == 0);
    assert(strcmp(collection_get(&collection, 0)->text, "") == 0);
    assert(collection_add(&collection, "long.txt") == 0);
    const Document *long_doc = collection_get(&collection, 1);
    assert(strlen(long_doc->text) == 10000);
    for (size_t i = 0; i < 10000; i++) {
        assert(long_doc->text[i] == 'x');
    }
    assert(collection_add(&collection, "long.txt") != 0);
    assert(collection_add(&collection, "does-not-exist.txt") != 0);
    assert(collection.count == 2);
    assert(collection_add(&collection, "a,\"b.txt") == 0);
    assert(collection_get(&collection, 2)->doc_id == 2);
    assert(collection_get(&collection, -1) == NULL);
    assert(collection_filename(&collection, 99) == NULL);

    /* Grow beyond the initial 8-document allocation. */
    for (int i = 0; i < 12; i++) {
        char path[40];
        snprintf(path, sizeof path, "extra%d.txt", i);
        write_fixture(path, "extra");
        assert(collection_add(&collection, path) == 0);
    }
    assert(collection.count == 15);
    assert(strcmp(collection_get(&collection, 1)->text + 9999, "x") == 0);
    assert(collection_export_csv(&collection, "inventory.csv") == 0);

    DocumentResult rows[] = {{2, 3.5, 1}, {0, 1.0, 1}};
    assert(results_export_csv(&collection, rows, 2, "results.csv") == 0);
    assert(results_export_csv(&collection, NULL, 0, "no_results.csv") == 0);
    write_fixture("preserved.csv", "keep");
    DocumentResult invalid = {99, 1.0, 1};
    assert(results_export_csv(&collection, &invalid, 1, "preserved.csv") != 0);
    assert(collection_export_csv(&collection, "missing-dir/out.csv") != 0);
    collection_free(&collection);
    collection_free(&collection);
    assert(collection.count == 0 && collection.documents == NULL);

    write_fixture("mixed.txt", "\r\nempty.txt\r\ndoes-not-exist.txt\r\nlong.txt");
    size_t failed = 999;
    assert(collection_load_manifest(&collection, "mixed.txt", &failed) == 1);
    assert(failed == 1 && collection.count == 2);
    assert(collection_get(&collection, 1)->doc_id == 1);
    assert(collection_load_manifest(&collection, "missing-manifest.txt", &failed) == -1);
    assert(collection.count == 2);
    collection_free(&collection);
    write_fixture("empty_manifest.txt", "");
    assert(collection_load_manifest(&collection, "empty_manifest.txt", &failed) == 0);
    assert(collection.count == 0 && failed == 0);
    collection_free(&collection);
    puts("PASS: loading, growth, IDs, invalid inputs, CSV and cleanup.");
    return EXIT_SUCCESS;
}
