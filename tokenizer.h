#ifndef TOKENIZER_H
#define TOKENIZER_H
#include <stddef.h>
typedef struct { 
   long totalTerms; 
   long uniqueTerms; 
} 
TokenStats;
typedef int (*TokenConsumer)(const char *token, void *context);
int tokenize_text(const char *text, TokenConsumer consume, void *context);

int tokenize_query(const char *text, char ***terms, size_t *count);
void query_terms_free(char **terms, size_t count);

int analyzeFile(const char *filename, TokenStats *stats);
#endif
