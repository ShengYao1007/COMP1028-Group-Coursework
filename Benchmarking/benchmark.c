/* Test executable: reuse the submission's collection builder and search modules. */
#define _POSIX_C_SOURCE 200809L
#define main interactive_main
#include "main.c"
#undef main

#include <stdint.h>
#include <sys/resource.h>
#include <time.h>

typedef struct {
    char **terms;
    size_t count;
    int *frequencies;
} Scan;

typedef struct {
    QueryResults query;
    SearchResult *ranked;
    int count;
    int shown;
} Run;

static double time_seconds(void)
{
    struct timespec stamp;
    if (clock_gettime(CLOCK_MONOTONIC, &stamp) != 0)
        exit(EXIT_FAILURE);
    return stamp.tv_sec + stamp.tv_nsec / 1e9;
}

static void free_run(Run *run)
{
    free(run->ranked);
    query_results_free(&run->query);
}

static int count_token(const char *word, void *context)
{
    Scan *scan = context;
    for (size_t i = 0; i < scan->count; ++i) {
        if (strcmp(word, scan->terms[i]) == 0) {
            if (scan->frequencies[i] == INT_MAX)
                return 0;
            ++scan->frequencies[i];
            break;
        }
    }
    return 1;
}

static int scan_collection(const DocumentCollection *docs, char **terms,
                           size_t count, QueryResults *result)
{
    result->term_count = count;
    if (!count)
        return 1;
    result->matches = calloc(docs->count, sizeof(QueryMatch));
    int *counts = calloc(count, sizeof(int));
    if ((!result->matches && docs->count) || !counts) {
        free(counts);
        return 0;
    }
    Scan scan = {terms, count, counts};
    for (size_t d = 0; d < docs->count; ++d) {
        memset(counts, 0, count * sizeof(int));
        if (!tokenize_text(docs->documents[d].text, count_token, &scan)) {
            free(counts);
            return 0;
        }
        size_t matched = 0;
        for (size_t i = 0; i < count; ++i)
            matched += counts[i] != 0;
        if (!matched)
            continue;
        int *row = malloc(count * sizeof(int));
        if (!row) {
            free(counts);
            return 0;
        }
        memcpy(row, counts, count * sizeof(int));
        result->matches[result->count++] = (QueryMatch){docs->documents[d].doc_id, row, matched};
    }
    free(counts);
    return 1;
}

static int run_search(const App *app, const char *text, int k, int linear, Run *run)
{
    char **terms = NULL;
    size_t count = 0;
    if (!tokenize_query(text, &terms, &count))
        return 0;

    int ok = linear ? scan_collection(&app->docs, terms, count, &run->query)
                    : query_collect(&app->index, (const char **)terms, count, &run->query) == 0;
    if (ok) {
        run->count = rank_documents(&run->query, &run->ranked);
        ok = run->count >= 0;
    }
    if (ok) {
        sort_results(run->ranked, run->count);
        run->shown = run->count < k ? run->count : k;
    }
    query_terms_free(terms, count);
    return ok;
}

static int same_results(const App *app, const Run *index, const Run *scan)
{
    if (index->count != scan->count || index->shown != scan->shown ||
        index->query.term_count != scan->query.term_count)
        return 0;
    const QueryMatch **rows = calloc(app->docs.count, sizeof(*rows));
    if (!rows && app->docs.count)
        return 0;
    for (size_t i = 0; i < scan->query.count; ++i) {
        const QueryMatch *row = &scan->query.matches[i];
        rows[row->doc_id] = row;
    }
    int same = 1;
    for (int i = 0; i < index->count; ++i) {
        const QueryMatch *left = &index->query.matches[i];
        const QueryMatch *right = rows[left->doc_id];
        if (index->ranked[i].doc_id != scan->ranked[i].doc_id ||
            index->ranked[i].score != scan->ranked[i].score || !right ||
            left->matched_terms != right->matched_terms ||
            memcmp(left->term_frequencies, right->term_frequencies,
                   index->query.term_count * sizeof(int)) != 0) {
            same = 0;
            break;
        }
    }
    free(rows);
    return same;
}

static void peak_rss(void)
{
    struct rusage usage;
    if (getrusage(RUSAGE_SELF, &usage) == 0) {
#ifdef __APPLE__
        printf("peak_bytes,%ld\n", usage.ru_maxrss);
#else
        printf("peak_bytes,%lld\n", (long long)usage.ru_maxrss * 1024);
#endif
    }
}

int main(int argc, char **argv)
{
    if (argc < 4 || (strcmp(argv[1], "build") && strcmp(argv[1], "compare") &&
                     strcmp(argv[1], "rank") && strcmp(argv[1], "indexed")))
        return EXIT_FAILURE;
    int k = atoi(argv[3]);
    if (k < 1)
        return EXIT_FAILURE;
    int compare = strcmp(argv[1], "compare") == 0;
    int ranked = strcmp(argv[1], "rank") == 0;
    int indexed = strcmp(argv[1], "indexed") == 0;

    App *app = calloc(1, sizeof(*app));
    if (!app)
        return EXIT_FAILURE;
    double begin = time_seconds();
    if (!build(app, argv[2])) {
        free(app);
        return EXIT_FAILURE;
    }
    double build_ms = (time_seconds() - begin) * 1000;
    printf("build,%.6f,%zu,%d,%ld,%d,%d\n", build_ms,
           app->docs.count, app->meta.fileCount - app->meta.documentCount, app->meta.collectionTotal,
           app->index.term_count, app->index.posting_count);
    int ok = 1;
    if (compare || ranked || indexed) {
        for (int a = 4; a < argc && ok; ++a) {
            Run direct = {0}, scan = {0};
            ok = run_search(app, argv[a], k, 0, &direct);
            if (ok && compare)
                ok = run_search(app, argv[a], k, 1, &scan) && same_results(app, &direct, &scan);
            if (ok && ranked) {
                printf("rank,%d", a - 4);
                for (int i = 0; i < direct.shown; ++i)
                    printf(",%d", direct.ranked[i].doc_id);
                putchar('\n');
            }
            int matches = direct.count;
            free_run(&direct);
            free_run(&scan);

            if (compare) {
                const int rounds = 5;
                const int repetitions[2] = {100, 3};
                for (int round = 0; round < rounds && ok; ++round) {
                    for (int position = 0; position < 2 && ok; ++position) {
                        int linear = (round + position) % 2;
                        double start = time_seconds();
                        double maximum_us = 0;
                        for (int repeat = 0; repeat < repetitions[linear] && ok; ++repeat) {
                            Run sample = {0};
                            double single = time_seconds();
                            ok = run_search(app, argv[a], k, linear, &sample);
                            if (ok)
                                ok = sample.count == matches;
                            free_run(&sample);
                            double elapsed_us = (time_seconds() - single) * 1e6;
                            if (elapsed_us > maximum_us)
                                maximum_us = elapsed_us;
                        }
                        if (ok)
                            printf("query,%d,%s,%d,%d,%.6f,%.6f,%d\n", a - 4,
                                   linear ? "linear" : "indexed", round + 1,
                                   repetitions[linear], (time_seconds() - start) * 1e6,
                                   maximum_us, matches);
                    }
                }
            }
        }
    }
    peak_rss();
    clear(app);
    free(app);
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
