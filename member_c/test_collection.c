#include "document.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char *argv[])
{
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <file1> <file2> ...\n", argv[0]);
        return EXIT_FAILURE;
    }

    /* 按传入的文件数量，分配文档数组并初始化 */
    Document *docs = calloc((size_t)(argc - 1), sizeof *docs);

    if (docs == NULL) {
        fprintf(stderr, "Could not allocate memory.\n");
        return EXIT_FAILURE;
    }

    int count = 0;
    int failed = 0;

    for (int i = 1; i < argc; i++) {
        if (document_load(&docs[count], argv[i], count) != 0) {
            fprintf(stderr, "Skipped: %s\n", argv[i]);
            failed++;
            continue;
        }

        count++;
    }

    /* 此时，所有成功加载的文档都保存在 docs 中 */
    for (int i = 0; i < count; i++) {
        printf("ID: %d | File: %s | Text bytes: %zu\n",
               docs[i].doc_id,
               docs[i].filename,
               strlen(docs[i].text));
    }

    printf("Loaded: %d | Failed: %d\n", count, failed);

    for (int i = 0; i < count; i++) {
        document_free(&docs[i]);
    }

    free(docs);

    return failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}