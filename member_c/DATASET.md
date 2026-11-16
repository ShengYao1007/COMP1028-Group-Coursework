# Development dataset

Source: UCI Twenty Newsgroups
https://archive.ics.uci.edu/dataset/113/twenty+newsgroups

Download the dataset and extract `20_newsgroups.tar.gz`. Arrange directories as:

```text
1028 coursework/
  member_c/                   # directory containing this module
    manifest_development.txt
    document.c
    collection.c
    demo_collection.c
  twenty+newsgroups/
    20_newsgroups/
      alt.atheism/
      comp.graphics/
      ...
      sci.space/
      ...
```

The module folder's name is arbitrary. Run commands from INSIDE it. The sibling
dataset directory must match the paths written in the manifest, or adjust those
paths to your own location. Do not put quotation marks around manifest entries.

## Exact subset and selection

`manifest_development.txt` is the exact ordered list of all 140 documents.
The subset was NOT randomly sampled. Topic directory names and document filenames
were sorted lexicographically. One document per topic was selected in each round,
until there were at least 50 documents and 100,000 alphabetic tokens. For this
archive that selected the first seven files in each of the 20 topic folders.
IDs follow manifest order, not the numeric original filenames.

Preliminary verification: 103,709 matches of `[A-Za-z]+`, including message
headers, and 670,610 raw file bytes. This is not a relevance benchmark or
proof of TF-IDF quality. Final corpus word counts must be checked using D's agreed
tokenization and header-processing rules.

Manifest SHA-256: `3311105b5e28da9eacf662359d57bb4ecedd6bdb59d14726886602b991bd1743`

## Run

```sh
clang -std=c11 -Wall -Wextra -Wpedantic document.c collection.c demo_collection.c -o demo_collection
./demo_collection manifest_development.txt
```

Expected first line: `Loaded: 140 | Failed: 0`.
Expected document IDs: 0 through 139.
Expected last line: `Saved: documents.csv`.
The CSV contains a header and 140 document rows; `text_bytes` is not a word count.
The program overwrites `documents.csv` on each export.

If any file is skipped, check the current working directory, extraction layout,
manifest paths and dataset version before assuming the C loader is incorrect.
