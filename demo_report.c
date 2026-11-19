#include <stdlib.h>
#include "report.h"

int main(void)
{
    /* Example documents: "solar solar energy" and "wind energy". */
    const CollectionStats stats = {
        .document_count = 2,
        .total_terms = 5,
        .unique_terms = 3,
        .posting_count = 4
    };

    if (report_write_statistics(stdout, &stats) != 0 ||
        fflush(stdout) == EOF) {
        fprintf(stderr, "Could not display statistics.\n");
        return EXIT_FAILURE;
    }

    if (report_save_statistics("report.csv", &stats) != 0) {
        fprintf(stderr, "Could not save report.csv.\n");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
