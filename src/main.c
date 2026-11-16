#include <stdio.h>
#include <string.h>
#include "tokenizer.h"

#define MAX_FILES 200
#define MAX_PATH_LENGTH 256

int main(void) {
    FILE *listFile;
    char filename[MAX_PATH_LENGTH];
    TokenStats stats;

    int documentCount = 0;
    long collectionTotal = 0;

    listFile = fopen("../filelist.txt", "r");

    if (listFile == NULL) {
        printf("Cannot open filelist.txt\n");
        return 1;
    }

    printf("===== DOCUMENT PROCESSING =====\n");

    while (documentCount < MAX_FILES &&
           fgets(filename, sizeof(filename), listFile) != NULL) {

        filename[strcspn(filename, "\r\n")] = '\0';

        if (filename[0] == '\0')
            continue;

        if (analyzeFile(filename, &stats)) {
            documentCount++;
            collectionTotal += stats.totalTerms;

            printf("\nDocument: %s\n", filename);
            printf("Total Terms: %ld\n", stats.totalTerms);
            printf("Unique Terms: %ld\n", stats.uniqueTerms);
        }
    }

    fclose(listFile);

    printf("\n===== COLLECTION STATISTICS =====\n");
    printf("Successfully processed documents: %d\n",
           documentCount);
    printf("Total Terms: %ld\n", collectionTotal);

    return 0;
}
