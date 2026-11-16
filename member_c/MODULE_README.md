# Member C: document loading and export (local draft)

Production sources: `document.h`, `document.c`, `collection.h`, `collection.c`.
`demo_collection.c` is a standalone demonstration, not the group's main menu.
Do not compile every `.c` together: the practice and test programs have separate mains.

## Build and run

Run from the directory containing these source files:

```sh
clang -std=c11 -Wall -Wextra -Wpedantic document.c collection.c demo_collection.c -o demo_collection
./demo_collection manifest_sample.txt
```

This writes `documents.csv` (overwriting an existing file at that path).
`manifest_sample.txt` contains one document path per line. Relative paths are resolved
against the terminal's current directory. The included sample manifest uses only `sample.txt`, so the first run needs no
external dataset. For larger tests, download the dataset and create a separate manifest.
The module reads text by path, including files without a `.txt` suffix.

## Integration contract

- Initialize a collection, load the manifest, then build the index using D's tokenizer.
- Successful documents have contiguous `int` IDs starting at 0, compatible with A's header.
- D can access each document's `doc_id` and `text` through `collection_get`.
- B/D can resolve an ID to a path through `collection_filename`.
- Paths are copied; texts and paths belong to the collection. Do not free borrowed pointers.
- Do not modify/free the collection while another module holds borrowed pointers.
- After loading new documents or replacing a collection, rebuild/invalidate the old index.
- Exact duplicate path strings are rejected. Different spellings of the same path
  are not canonicalized and can load the same physical file twice.
- Missing/unreadable files are skipped and counted by the manifest loader. Empty files are valid.
- Inputs are plain text without embedded NUL bytes. Stopwords and normalization belong to D.
- Inventory export reports text bytes, not word counts or unique terms. Those statistics
  must be supplied by D/A for the full Part 6 report.
- `DocumentResult` is a proposed export row, NOT B's confirmed result structure.
  `results_export_csv` preserves supplied order and scores; an adapter or shared
  type must be agreed when B's actual code is available.
- CSV exports quote paths and escape double quotes. Output errors return failure;
  a write failure can leave an incomplete output file.

## Verification performed (2026-11-15)

- C11 build with Wall/Wextra/Wpedantic: no warnings.
- AddressSanitizer and UndefinedBehaviorSanitizer: no diagnostics in exercised tests.
- Demo: 3 documents, IDs 0/1/2, ID lookup and inventory export.
- Tests: empty file, 10,000-byte file, array expansion beyond 8 documents,
  duplicate path, missing file, invalid ID, mixed-success CRLF manifest,
  missing/empty manifest, repeated cleanup, failed output opening,
  zero search results and invalid result ID.
- CSV independently parsed with Python: escaped path round-trip, result order,
  byte sizes, header-only empty results and existing output preserved on invalid ID.
- Windows compilation and full integration with A/B/D remain to be verified.

The tests demonstrate covered cases, not a proof of absence of memory leaks.
Record AI assistance and your own checks truthfully in the course's AI Usage Log.


## Reproduce the development corpus test

See `DATASET.md` for the download source, directory layout, exact 140-document
manifest, selection method, expected output and preliminary word-count rule.
The large dataset itself is not bundled in this module.

## Run the tests on macOS

Run these builds from the directory containing the source files. Build each main
separately. A successful build normally prints nothing.

```sh
clang -std=c11 -Wall -Wextra -Wpedantic document.c test_document.c -o test_document
./test_document sample.txt
./test_document no_such_file.txt
```

The first run prints ID 0, the path and sample text. The missing-file run should
print an error, return a nonzero exit status, and return control to the terminal.

```sh
clang -std=c11 -Wall -Wextra -Wpedantic document.c test_collection.c -o test_collection
./test_collection sample.txt no_such_file.txt
```

Expected: `Loaded: 1 | Failed: 1`. This earlier test driver accepts paths directly;
`demo_collection` instead accepts a manifest path. This explains the two drivers.

```sh
clang -std=c11 -Wall -Wextra -Wpedantic document.c collection.c test_module.c -o test_module
mkdir -p test_output
cd test_output
../test_module
cd ..
```

`test_module` creates fixtures and CSV files. Always run it in an isolated test
directory. Missing-file/output-path messages are deliberate test cases. It should
finish with `PASS: loading, growth, IDs, invalid inputs, CSV and cleanup.`
Tests exercise covered cases, not all possible failures. This test uses a filename
containing a double quote, which is legal on macOS but not Windows; adapt that CSV
escaping fixture before running the test on Windows. Windows validation is pending.

Do not upload generated executables or `test_output` with the source package.
