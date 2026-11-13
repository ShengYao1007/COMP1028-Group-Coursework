#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Posting{
    int doc_id;
    int frequency;
    struct Posting *next;

}Posting;

typedef struct TermNode{
    char *word;
    Posting *postings;
    struct TermNode *next;

}TermNode;

typedef struct{
    TermNode *terms;
    int term_count;
    int posting_count;
}InvertedIndex;


void index_init(InvertedIndex *index){
    if(index ==NULL){
        return;
    }

    index-> terms = NULL;
    index-> term_count = 0;
    index-> posting_count = 0;
}

int index_add(InvertedIndex *index, const char *word, int doc_id);

const Posting *index_lookup(const InvertedIndex *index, const char *word);

void index_free(InvertedIndex *index);