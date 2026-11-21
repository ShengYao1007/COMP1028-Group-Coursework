#ifndef PERSISTENT_INDEX_H
#define PERSISTENT_INDEX_H

#include "inverted_index.h"

#define MAX_FILES 200
#define MAX_PATH_LENGTH 512

typedef struct {
    char filenames[MAX_FILES][MAX_PATH_LENGTH];//original file list
    char indexedFiles[MAX_FILES][MAX_PATH_LENGTH];
    int fileCount;
    int documentCount;
    long collectionTotal;
} IndexCollection;

int save_index(const char *path, const InvertedIndex *index,
               const IndexCollection *collection);
int load_index(const char *path, InvertedIndex *index, IndexCollection *collection);

#endif
