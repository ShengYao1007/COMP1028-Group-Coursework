
#include <stdio.h>
#include "query.h"
#include "ranking.h"

int main(void) {

    InvertedIndex index;
    QueryResults query_results = {0};
    SearchResult results[10];

    const char *query_terms[] = {"computer", "science"};

    int result_count;
    size_t i;

    //Initialize inverted index
    index_init(&index);


    //Document 0: computer = 3, science = 1 
    index_add(&index, "computer", 0);
    index_add(&index, "computer", 0);
    index_add(&index, "computer", 0);
    index_add(&index, "science", 0);

    //Document 1: computer = 1, science = 2
    index_add(&index, "computer", 1);
    index_add(&index, "science", 1);
    index_add(&index, "science", 1);

    //same as before
    index_add(&index, "computer", 2);
    index_add(&index, "computer", 2);
    index_add(&index, "science", 2);

    if (query_collect(
            &index,
            query_terms,
            2,
            &query_results) != 0) {

        printf("Query collection failed.\n");
        index_free(&index);
        return 1;
    }

    //Calculate relevance scores
    result_count = rank_documents(
        &query_results,
        results,
        10
    );

    if (result_count < 0) {
        printf("Ranking failed.\n");

        query_results_free(&query_results);
        index_free(&index);

        return 1;
    }

    //Sort documents by relevance score
    sort_results(results, result_count);

    //show ranked search results
    printf("===== INTEGRATION TEST =====\n");

    for (i = 0; i < (size_t)result_count; i++) {
        printf("Document ID: %d | Score: %ld\n",
               results[i].doc_id,
               results[i].score);
    }

    query_results_free(&query_results);
    index_free(&index);   //release memory

    return 0;
}
