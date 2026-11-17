#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

void index_init(InvertedIndex *index) {
    if (index == NULL) {
        return;
    }

    index->terms = NULL;
    index->term_count = 0;
    index->posting_count = 0;
}

static TermNode *find_term(const InvertedIndex *index, const char *word) {
    TermNode *term = index->terms;

    while (term != NULL) {
        if (strcmp(term->word, word) == 0) {
            return term;
        }
        term = term->next;
    }

    return NULL;
}

int index_add(InvertedIndex *index, const char *word, int doc_id) {
    TermNode *term;
    Posting *posting;

    if (index == NULL || word == NULL || word[0] == '\0' || doc_id < 0) {
        return 0;
    }

    term = find_term(index, word);

    if (term != NULL) {
        posting = term->postings;

        while (posting != NULL) {
            if (posting->doc_id == doc_id) {
                posting->frequency++;
                return 1;
            }
            posting = posting->next;
        }
    }

    posting = malloc(sizeof(Posting));//申请内存
    if (posting == NULL) {
        return 0;
    }

    //case1: term 已存在，但是 doc_id 新的
    posting->doc_id = doc_id;
    posting->frequency = 1;

    //case2: term 新的，需要创建 TermNode
    if (term == NULL) {
        term = malloc(sizeof(TermNode));//申请内存

        if (term == NULL) {//c1: posting成功，termnode失败
            free(posting);
            return 0;
        }

        term->word = malloc(strlen(word) + 1);//给word申请内存:length+1
        if (term->word == NULL) {
            free(term);
            free(posting);
            return 0;
        }

        strcpy(term->word, word);
        term->postings = NULL;
        term->next = index->terms;
        index->terms = term;//回到first one
        index->term_count++;
    }

    posting->next = term->postings;
    term->postings = posting;
    index->posting_count++;
    return 1;
}

const Posting *index_lookup(const InvertedIndex *index, const char *word) {// 只查找，不修改
    TermNode *term;

    if (index == NULL || word == NULL) {
        return NULL;
    }

    term = find_term(index, word);
    if (term == NULL) {
        return NULL;
    }

    return term->postings;//回到起点postings
}

void index_free(InvertedIndex *index) {//释放index过程中的内存
    TermNode *term;

    if (index == NULL) {
        return;
    }

    term = index->terms;//下一个
    while (term != NULL) {
        TermNode *next_term = term->next;//保存
        Posting *posting = term->postings;

        while (posting != NULL) {
            Posting *next_posting = posting->next;
            free(posting);
            posting = next_posting;
        }

        free(term->word);
        free(term);
        term = next_term;
    }

    index_init(index);//释放完后，重新初始化index
}