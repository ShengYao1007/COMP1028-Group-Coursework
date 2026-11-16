#ifndef TOKENIZER_H
#define TOKENIZER_H

typedef struct {
    long totalTerms;
    long uniqueTerms;
} TokenStats;

int analyzeFile(const char *filename, TokenStats *stats);

#endif