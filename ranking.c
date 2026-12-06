#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include "ranking.h"

//purpose: Calculate the relevance score for each matched document
int rank_documents(
    const QueryResults *query_results,
     SearchResult **results
) {
    size_t i, j;

    //Check whether the input parameters are valid
    if (query_results == NULL || results == NULL) {
        return -1;
    }
    *results = NULL;
    if(query_results -> count > INT_MAX){
        return -1;
    }
    
    if (query_results->count > 0 && query_results->matches == NULL) {
        return -1;
    }

    //create memory results
     if (query_results->count > 0) {
        *results = malloc(query_results->count * sizeof(SearchResult));

        if (*results == NULL) {
            return -1;
        }
    }
   
    //calculate score foe each document
    for (i = 0; i < query_results->count; i++) {

        long score = 0;

        if (query_results->term_count > 0 && query_results->matches[i].term_frequencies == NULL) {
            free(*results);
            *results = NULL;
            return -1;
        }

        //Calculate the total frequency of all query terms
        for (j = 0; j < query_results->term_count; j++) {
            int frequency = query_results->matches[i].term_frequencies[j];
            if (frequency < 0 || score > LONG_MAX - frequency){
                free(*results);
                *results = NULL;
            return -1;
            } 
            score = score + frequency;
        }

        //put result(document and score)
        (*results)[i].doc_id = query_results->matches[i].doc_id;
        (*results)[i].score = score;
    }

    return (int)query_results->count;
}

    //use bubble sort to compare next results
    void sort_results(SearchResult results[], int result_count) {
    int i, j;
    SearchResult temp;

    if (results == NULL || result_count < 2){
        return;
    }
    for (i = 0; i < result_count - 1; i++) {
        for (j = 0; j < result_count - i - 1; j++) {

            //If scores are equal, use document ID to sort
            if (results[j].score < results[j + 1].score ||
                (results[j].score == results[j + 1].score &&
                 results[j].doc_id > results[j + 1].doc_id)) {

                temp = results[j];
                results[j] = results[j + 1];
                results[j + 1] = temp;
            }
        }
    }
}
