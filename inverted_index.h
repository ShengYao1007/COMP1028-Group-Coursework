#ifndef INVERTED_INDEX_H
#define INVERTED_INDEX_H

typedef struct Posting {
    int doc_id;
    int frequency;
    struct Posting *next;

} Posting;

typedef struct TermNode {
    char *word;
    Posting *postings;
    struct TermNode *next;

} TermNode;

typedef struct {
    TermNode *terms;
    int term_count;
    int posting_count;
    
} InvertedIndex;

void index_init(InvertedIndex *index);

int index_add(InvertedIndex *index, const char *word, int doc_id);

const Posting *index_lookup(const InvertedIndex *index, const char *word);

void index_free(InvertedIndex *index);

#endif