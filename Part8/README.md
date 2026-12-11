# COMP1028 Part 8 regression evidence

macOS arm64, Apple Clang, 11 December 2026. `part8_results.csv` shows the verdict and expected output for each of the 25 cases. `part8_transcript.txt` includes standard output, standard error and exit codes. The script builds a temporary executable with AddressSanitizer and UndefinedBehaviorSanitizer and creates all fixtures in a temporary directory.

From the group package root:

```sh
python3 Part8/run_part8.py
```

By default, the script prints the path of a fresh temporary results directory. To keep rerun results elsewhere, pass `--output` with a new directory. Stored results are protected from overwrites.

`part8_leaks.txt` is a separate macOS `leaks --atExit` run of 30 iterations of loading, querying and rejecting a missing snapshot, followed by exit. LeakSanitizer is unavailable on the tested Apple Clang setup, so leak checking used the macOS tool. The same-name snapshot case saves collection A, replaces it with different data from collection B and confirms that a fresh process retrieves B.
