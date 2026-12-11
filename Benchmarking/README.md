# COMP1028 benchmark evidence

The 11 December 2026 measurements use the submitted C source on macOS arm64 with Apple Clang 21 in C11 mode at `-O2`. `benchmark_summary.json` records the exact source hashes.

## Search timings

`timing_record.csv` contains raw rounds. `timing_by_query.csv` groups the measurements by query. `benchmark_summary.json` contains index-build runs, process peak RSS and whole-query aggregates. `part4_timing_2026-12-05.txt` is the older query-stage-only timing record.

- **Correctness.** The benchmark compares ranked document IDs, scores and query-term frequencies. Both methods use the same C tokenizer, scoring and sorting. The indexed method reads postings. The linear scan tokenises the loaded text for each query.
- **Search timing.** Each corpus uses eight queries and K = 5. Five rounds alternate the method order, with 100 indexed searches or 3 scans per round. Elapsed time includes query tokenisation, retrieval, ranking, choosing K and releasing results. Search timing excludes console output and file reads. The reported maximum describes the observed samples, and throughput describes the sequential workload.
- **Build and memory.** The build measurement includes loading, tokenisation, indexing and initial statistics. Peak RSS measures the whole process.

## Stage 2 quality validation

Cranfield source dataset for reproduction is [the University of Glasgow archive](https://ir.dcs.gla.ac.uk/resources/test_collections/cran/cran.tar.gz). The archive MD5 is `1730f7be572d95a5a4b56c59a7b900a5`. The public collection describes queries and their human relevance judgements. [ir_datasets Cranfield documentation](https://ir-datasets.com/cranfield.html)

The subset is original document IDs 1 through 1000. The document text uses title and abstract. Source documents 471 and 995 are empty and were retained. The run evaluates all 225 queries by their 1-based position in `cran.qry`, matching the IDs in `cranqrel`. The original positive grades 1 through 4 are treated as binary relevant; the archive's -1 entries are excluded. For the 209 queries with at least one judged-relevant document in the subset, Precision@K uses K as denominator, Recall@K uses the number of judged-relevant documents in the subset, and MRR uses the full returned ranking. A query with a relevant document in the subset but no relevant result gets reciprocal rank 0. The other 16 queries are retained in the raw output with blank metric fields.

`cranfield_qrels.csv` holds the 1,236 positive judgements in the subset. `cranfield_metrics.csv` holds the per-query metrics and ranking in original Cranfield document IDs. These are evaluation data and are independent of the application's runtime configuration.

## Reproduce locally

From the group package root, after obtaining the archive above:

```sh
python3 Benchmarking/run_benchmarks.py --cranfield-archive /path/to/cran.tar.gz
```

The driver compiles a separate benchmark executable and prints the path of a fresh temporary results directory. Pass `--output` with a new directory to keep rerun results elsewhere. Stored results are protected from overwrites.
