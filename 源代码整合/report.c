#include "report.h"

int report_write_statistics(FILE *output, const CollectionStats *stats)
{
    if (output == NULL || stats == NULL) {
        return 1;
    }

    int written = fprintf(output,
        "metric,value\n"
        "document_count,%zu\n"
        "total_terms,%zu\n"
        "unique_terms,%zu\n"
        "posting_count,%zu\n",
        stats->document_count,
        stats->total_terms,
        stats->unique_terms,
        stats->posting_count);

    return written < 0 || ferror(output);
}

int report_save_statistics(const char *path, const CollectionStats *stats)
{
    if (path == NULL || path[0] == '\0' || stats == NULL) {
        return 1;
    }

    FILE *output = fopen(path, "w");
    if (output == NULL) {
        return 1;
    }

    int status = report_write_statistics(output, stats);
    if (fclose(output) == EOF) {
        status = 1;
    }
    return status;
}
