
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "tokenizer.h"

#define MAX_WORD_LENGTH 256

typedef struct WordNode {
    char word[MAX_WORD_LENGTH];
    struct WordNode *next;
} WordNode;

int wordExists(WordNode *head, const char *word) {
    WordNode *current = head;

    while (current != NULL) {
        if (strcmp(current->word, word) == 0) {
            return 1;
        }

        current = current->next;
    }

    return 0;
}

void addUniqueWord(WordNode **head, const char *word) {
    WordNode *newNode;

    if (wordExists(*head, word)) {
        return;
    }

    newNode = malloc(sizeof(WordNode));

    if (newNode == NULL) {
        printf("Memory allocation failed.\n");
        return;
    }

    strcpy(newNode->word, word);

    newNode->next = *head;
    *head = newNode;
}

void freeWords(WordNode *head) {
    WordNode *current = head;
    WordNode *temp;

    while (current != NULL) {
        temp = current;
        current = current->next;
        free(temp);
    }
}

int analyzeFile(const char *filename, TokenStats *stats, InvertedIndex *index,int doc_id) {
    FILE *file;
    WordNode *wordList = NULL;

    char word[MAX_WORD_LENGTH];
    int ch;
    int length = 0;

    stats->totalTerms = 0;
    stats->uniqueTerms = 0;

    file = fopen(filename, "r");

    if (file == NULL) {
        printf("Cannot open: %s\n", filename);
        return 0;
    }

    while ((ch = fgetc(file)) != EOF) {
        if (isalnum((unsigned char)ch)) {
            if (length < MAX_WORD_LENGTH - 1) {
                word[length] = (char)tolower((unsigned char)ch);
                length++;
            }
        } else {
            if (length > 0) {
                word[length] = '\0';

                stats->totalTerms++;
                addUniqueWord(&wordList, word);
               if (!index_add(index, word, doc_id)) {
               printf("Failed to index word: %s\n", word);
               }
            
                length = 0;
            }
        }
    }

    if (length > 0) {
        word[length] = '\0';
        stats->totalTerms++;
        addUniqueWord(&wordList, word);
        if (!index_add(index, word, doc_id)) {
        printf("Failed to index word: %s\n", word);
        }
    }

    fclose(file);

    {
        WordNode *current = wordList;

        while (current != NULL) {
            stats->uniqueTerms++;
            current = current->next;
        }
    }

    freeWords(wordList);

    return 1;
}
