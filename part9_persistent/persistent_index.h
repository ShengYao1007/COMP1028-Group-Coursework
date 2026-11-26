#ifndef PERSISTENT_INDEX_H
#define PERSISTENT_INDEX_H

#include "inverted_index.h"

#define MAX_FILES 200// max 200 paths
#define MAX_PATH_LENGTH 512// bytes

typedef struct {
    char filenames[MAX_FILES][MAX_PATH_LENGTH];//original file list
    char indexedFiles[MAX_FILES][MAX_PATH_LENGTH];
    int fileCount;//file list: total file(include failed)
    int documentCount;//files have index
    long collectionTotal;
} IndexCollection;

int save_index(const char *path, const InvertedIndex *index,
               const IndexCollection *collection);
int load_index(const char *path, InvertedIndex *index, IndexCollection *collection);

#endif
