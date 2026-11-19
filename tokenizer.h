#ifndef TOKENIZER_H
#define TOKENIZER_H
#include "inverted_index.h"

typedef struct {
    long totalTerms;
    long uniqueTerms;
} TokenStats;

int analyzeFile(const char *filename,TokenStats *stats,InvertedIndex *index, int doc_id);

#endif