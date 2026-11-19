//Header Guard：prevent multiple inclusion
#ifndef RANKING_H
#define RANKING_H

#include "query.h"  //use posting

typedef struct {
    int doc_id;  //save the document number
    long score;  //svae score
} SearchResult;

int rank_documents(
    const QueryResults *query_results, //no need multiple search inverted index
    SearchResult results[],
    int result_capacity  //max result
);

void sort_results(SearchResult results[], int result_count);

#endif