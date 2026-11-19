
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <limits.h>  //integer

#include "tokenizer.h"
#include "query.h"
#include "ranking.h"

#define MAX_FILES 200
#define MAX_PATH_LENGTH 512
#define MAX_INPUT_LENGTH 512
#define MAX_QUERY_TERMS 20
#define MAX_WORD_LENGTH 64

char filenames[MAX_FILES][MAX_PATH_LENGTH];

char indexedFiles[MAX_FILES][MAX_PATH_LENGTH];  //prevent the file can not open

//Collection information
int fileCount = 0;
int documentCount = 0;
long collectionTotal = 0;

InvertedIndex invertedIndex;
int indexBuilt = 0;

//Latest search results 
SearchResult lastResults[MAX_FILES];
int lastResultCount = 0;
char lastQuery[MAX_INPUT_LENGTH] = "";

void remove_newline(char *text) {
    text[strcspn(text, "\r\n")] = '\0';
}


//Prevent invalid menu choices or malformed input from causing crashes
int read_integer(int min, int max, int *value) {
    char input[MAX_INPUT_LENGTH];
    char *end;
    long number;

    if (fgets(input, sizeof(input), stdin) == NULL) {
        return -1;
    }

    //reject too long input line
    if (strchr(input, '\n') == NULL &&
        strchr(input, '\r') == NULL &&
        !feof(stdin)) {

        int ch;

        while ((ch = getchar()) != '\n' && ch != EOF) {
    
        }

        return 0;
    }

    number = strtol(input, &end, 10);  //switch string to integer

    if (end == input) {
        return 0;
    }

    while (isspace((unsigned char)*end)) {
        end++;
    }

    if (*end != '\0') {
        return 0;
    }

    if (number < min || number > max) {
        return 0;
    }

    *value = (int)number;

    return 1;
}


//Load file (filelist.txt)
void load_collection(void) {
    FILE *listFile;
    char filename[MAX_PATH_LENGTH];

    listFile = fopen("../filelist.txt", "r");

    if (listFile == NULL) {
        printf("\nError: Cannot open ../filelist.txt\n");
        return;
    }

    //release previous index and data
    index_free(&invertedIndex);

    fileCount = 0;
    documentCount = 0;
    collectionTotal = 0;
    indexBuilt = 0;
    lastResultCount = 0;
    lastQuery[0] = '\0';

    while (fileCount < MAX_FILES &&
           fgets(filename, sizeof(filename), listFile) != NULL) {

        remove_newline(filename);

        if (filename[0] == '\0') {
            continue;
        }

        strcpy(filenames[fileCount], filename);
        fileCount++;
    }

    fclose(listFile);

    printf("\n===== LOAD COLLECTION =====\n");
    printf("Collection loaded successfully.\n");
    printf("Files listed: %d\n", fileCount);

    if (fileCount == MAX_FILES) {
        printf("Warning: Maximum file limit reached.\n");
    }
}


//connect with task 2
void build_index(void) {
    int i;
    TokenStats stats;

    if (fileCount == 0) {
        printf("\nPlease load the collection first.\n");
        return;
    }

    index_free(&invertedIndex);

    documentCount = 0;
    collectionTotal = 0;
    indexBuilt = 0;
    lastResultCount = 0;
    lastQuery[0] = '\0';

    printf("\n===== BUILD INDEX =====\n");

    for (i = 0; i < fileCount; i++) {

        if (analyzeFile(
                filenames[i],
                &stats,
                &invertedIndex,
                documentCount)) {  //use analyzeFile()

            strcpy(indexedFiles[documentCount], filenames[i]);

            documentCount++;
            collectionTotal += stats.totalTerms;

            printf("Processed: %s\n", filenames[i]);

        } else {
            printf("Failed to process: %s\n", filenames[i]);
        }
    }

    indexBuilt = 1;

    printf("\nIndex building completed.\n");
    printf("Successfully processed documents: %d\n",
           documentCount);
}

void show_statistics(void) {

    if (!indexBuilt) {
        printf("\nPlease build the index first.\n");
        return;
    }

    printf("\n===== COLLECTION STATISTICS =====\n");

    printf("Files listed: %d\n", fileCount);

    printf("Successfully processed documents: %d\n",
           documentCount);  //show file number

    printf("Total Terms: %ld\n", collectionTotal);  //show total word number

    printf("Unique Indexed Terms: %d\n",
           invertedIndex.term_count);  //show not the same word number

    printf("Total Postings: %d\n",
           invertedIndex.posting_count);  //show total posting number
}

//ueser input keyword
int prepare_query(
    const char *input,
    char storage[][MAX_WORD_LENGTH],
    const char *terms[]
) {
    char word[MAX_WORD_LENGTH];

    int length = 0;
    int tooLong = 0;
    int count = 0;

    int i;
    int duplicate;

    while (1) {

        unsigned char ch = (unsigned char)*input;

        if (isalnum(ch)) {  //Tokenization

            if (length < MAX_WORD_LENGTH - 1) {
                word[length++] = (char)tolower(ch);  //Normalization
            } else {
                tooLong = 1;
            }

        } else if (length > 0) {

            word[length] = '\0';

            if (!tooLong && count < MAX_QUERY_TERMS) {

                duplicate = 0;

                /* Check for duplicate query terms */
                for (i = 0; i < count; i++) {

                    if (strcmp(storage[i], word) == 0) {  //exist or not
                        duplicate = 1;
                        break;
                    }
                }

                if (!duplicate) {
                    strcpy(storage[count], word);

                    terms[count] = storage[count];

                    count++;
                }
            }

            length = 0;
            tooLong = 0;
        }

        if (*input == '\0') {
            break;
        }

        input++;
    }

    return count;
}


//search documents and rank the results(task 4 and 5)
void search_documents(void) {

    char input[MAX_INPUT_LENGTH];

    char queryStorage[MAX_QUERY_TERMS][MAX_WORD_LENGTH];

    const char *queryTerms[MAX_QUERY_TERMS];

    int queryCount;
    int resultCount;
    int i;

    QueryResults queryResults = {0};

    if (!indexBuilt) {
        printf("\nPlease build the index first.\n");
        return;
    }

    printf("\n===== SEARCH =====\n");

    printf("Enter search keywords: ");

    if (fgets(input, sizeof(input), stdin) == NULL) {
        printf("Input error.\n");
        return;
    }


    if (strchr(input, '\n') == NULL &&
        !feof(stdin)) {

        int ch;

        while ((ch = getchar()) != '\n' && ch != EOF) {
            
        }

        printf("Query is too long. Please try again.\n");
        return;
    }

    remove_newline(input);

    queryCount = prepare_query(
        input,
        queryStorage,
        queryTerms
    );

    if (queryCount == 0) { 
        printf("Invalid query. Please enter valid keywords.\n");
        return;
    }

    if (queryCount == MAX_QUERY_TERMS) {
        printf("Using a maximum of %d distinct query terms.\n",
               MAX_QUERY_TERMS);
    }

    // task 4collect matching documents(ues task 4 function)
    if (query_collect(
            &invertedIndex,
            queryTerms,
            (size_t)queryCount,
            &queryResults) != 0) {

        printf("Query collection failed.\n");

        query_results_free(&queryResults);

        return;
    }

    //task5
    resultCount = rank_documents(
        &queryResults,
        lastResults,
        MAX_FILES
    );

    if (resultCount < 0) {

        printf("Ranking failed.\n");

        query_results_free(&queryResults);

        return;
    }

    sort_results(lastResults, resultCount);

    lastResultCount = resultCount;

    strcpy(lastQuery, input);

    printf("\n===== SEARCH RESULTS =====\n");

    printf("Query: %s\n", input);

    if (resultCount == 0) {

        printf("No matching documents found.\n");

    } else {

        printf("Matching documents: %d\n\n",
               resultCount);

        for (i = 0; i < resultCount; i++) {

            printf("Rank: %d\n", i + 1);

            printf("Document ID: %d\n",
                   lastResults[i].doc_id);

            printf("Score: %ld\n",
                   lastResults[i].score);

            printf("File: %s\n\n",
                   indexedFiles[lastResults[i].doc_id]);
        }
    }

    //release memory
    query_results_free(&queryResults);
}

void view_document(void) {  //let ueser look unique information

    int docID;
    int inputStatus;

    FILE *document;

    char line[MAX_INPUT_LENGTH];

    if (!indexBuilt) {
        printf("\nPlease build the index first.\n");
        return;
    }

    if (documentCount == 0) {
        printf("\nNo documents are available.\n");
        return;
    }

    printf("\n===== VIEW DOCUMENT =====\n");

    printf("Enter Document ID (0 - %d): ",
           documentCount - 1);

    inputStatus = read_integer(
        0,
        documentCount - 1,
        &docID
    );

    if (inputStatus == -1) {
        printf("Input ended.\n");
        return;
    }

    if (inputStatus == 0) {
        printf("Invalid Document ID.\n");
        return;
    }

    document = fopen(indexedFiles[docID], "r");  //indexfile：document ID throuth this distirbute

    if (document == NULL) {
        printf("Cannot open document.\n");
        return;
    }

    printf("\n===== DOCUMENT %d =====\n", docID);

    printf("File: %s\n\n", indexedFiles[docID]);

    while (fgets(line, sizeof(line), document) != NULL) {
        printf("%s", line);
    }

    fclose(document);

    printf("\n\n===== END OF DOCUMENT =====\n");
}

void save_results(void) {

    FILE *report;

    int i;

    if (lastResultCount == 0) {
        printf("\nNo search results available to save.\n");
        return;
    }

    report = fopen("search_report.txt", "w");  //w: input mode

    if (report == NULL) {
        printf("\nCannot create search_report.txt\n");
        return;
    }

    fprintf(report, "===== SEARCH REPORT =====\n");

    fprintf(report, "Query: %s\n", lastQuery);

    fprintf(report, "Matching documents: %d\n\n",
            lastResultCount);

    for (i = 0; i < lastResultCount; i++) {

        fprintf(report, "Rank: %d\n", i + 1);

        fprintf(report, "Document ID: %d\n",
                lastResults[i].doc_id);

        fprintf(report, "Score: %ld\n",
                lastResults[i].score);

        fprintf(report, "File: %s\n\n",
                indexedFiles[lastResults[i].doc_id]);
    }

    fclose(report);

    printf("\nSearch report saved successfully.\n");

    printf("File: search_report.txt\n");
}


//main menu 
void display_menu(void) {

    printf("\n========================================\n");

    printf("       INFORMATION RETRIEVAL SYSTEM\n");

    printf("========================================\n");

    printf("1. Load Collection\n");

    printf("2. Build Index\n");

    printf("3. Show Statistics\n");

    printf("4. Search\n");

    printf("5. View Document\n");

    printf("6. Save Results / Report\n");

    printf("0. Exit\n");

    printf("========================================\n");

    printf("Enter your choice: ");
}



int main(void) {

    int choice;
    int inputStatus;

    index_init(&invertedIndex);

    do {

        display_menu();

        inputStatus = read_integer(0, 6, &choice);

        if (inputStatus == -1) {
            printf("\nInput ended. Exiting the system...\n");
            break;
        }

        if (inputStatus == 0) {
            printf("\nInvalid input. Please enter a number between 0 and 6.\n");
            continue;
        }

        switch (choice) {

            case 1:
                load_collection();
                break;

            case 2:
                build_index();
                break;

            case 3:
                show_statistics();
                break;

            case 4:
                search_documents();
                break;

            case 5:
                view_document();
                break;

            case 6:
                save_results();
                break;

            case 0:
                printf("\nExiting the system...\n");
                break;

            default:
                printf("\nInvalid menu choice.\n");
                break;
        }

    } while (choice != 0);

    //Release memory
    index_free(&invertedIndex);

    printf("Memory released successfully.\n");

    printf("Goodbye!\n");

    return 0;
}

