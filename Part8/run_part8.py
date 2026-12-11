"""Run submission-menu regression cases in an isolated macOS build."""
from pathlib import Path
import argparse
import csv
import os
import platform
import re
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--software", type=Path, default=Path(__file__).resolve().parents[1] / "Software")
parser.add_argument("--output", type=Path, help="new results directory (default: a fresh temporary directory)")
args = parser.parse_args()
if args.output is None:
    args.output = Path(tempfile.mkdtemp(prefix='comp1028-part8-results-'))
else:
    try:
        args.output.mkdir(parents=True)
    except FileExistsError:
        parser.error(f"{args.output} already exists. Choose a fresh --output directory.")
print(f"Results directory: {args.output.resolve()}", flush=True)
rows = []
transcript = []

with tempfile.TemporaryDirectory(prefix="comp1028-part8-") as temporary:
    work = Path(temporary)
    binary = work / "search"
    compiler = os.environ.get("CC", "clang")
    sources = sorted((args.software / "src").resolve().glob("*.c"))
    flags = ["-std=c11", "-O1", "-g", "-fno-omit-frame-pointer", "-fsanitize=address,undefined"]
    built = subprocess.run([compiler, *flags, *map(str, sources), "-o", str(binary)], capture_output=True, text=True, check=True)
    version = subprocess.check_output([compiler, "--version"], text=True).splitlines()[0]
    transcript.append(f"{platform.platform()}\n{version}\nFlags: {' '.join(flags)}\nApple Clang reports LeakSanitizer unavailable. Leak checks are separate.\n{built.stderr}")
    environment = dict(os.environ, ASAN_OPTIONS="detect_leaks=0:halt_on_error=1", UBSAN_OPTIONS="halt_on_error=1")

    def put(name, value):
        path = work / name
        if isinstance(value, bytes):
            path.write_bytes(value)
        else:
            path.write_text(value, encoding="utf-8")

    def case(name, inputs, expected, check=None):
        try:
            result = subprocess.run(
                [binary], input=inputs, cwd=work, env=environment,
                capture_output=True, text=True, timeout=25,
            )
        except subprocess.TimeoutExpired as error:
            reason = "Timed out after 25 seconds"
            rows.append((name, "FAIL", " / ".join(expected), reason))
            stdout = (error.stdout or b"").decode("utf-8", errors="replace")
            stderr = (error.stderr or b"").decode("utf-8", errors="replace")
            transcript.append(
                f"\n{'=' * 22} {name}\nINPUT: {inputs!r}\n{reason}\n"
                f"STDOUT\n{stdout}\nSTDERR\n{stderr}"
            )
            return
        output = result.stdout + result.stderr
        unmet = [item for item in expected if item not in output]
        if check is not None and not check(output):
            unmet.append("additional output or file assertion")
        sanitizer = "AddressSanitizer" in result.stderr or "runtime error:" in result.stderr
        passed = result.returncode == 0 and not sanitizer and not unmet
        rows.append((name, "PASS" if passed else "FAIL", " / ".join(expected),
                     f"Exit {result.returncode}" + (f"; missing: {unmet}" if unmet else "")))
        transcript.append(f"\n{'=' * 22} {name}\nINPUT: {inputs!r}\nEXIT: {result.returncode}\n"
                          f"STDOUT\n{result.stdout}\nSTDERR\n{result.stderr}")

    put("a.txt", "solar solar energy\n")
    put("b.txt", "energy wind\n")
    put("empty.txt", "")
    put("binary.txt", b"solar\x00wind\n")
    put("valid.txt", "a.txt\nb.txt\n")
    put("changed.txt", "wind wind wind\n")
    put("replacement.txt", "changed.txt\n")
    put("mixed.txt", "missing.txt\na.txt\nempty.txt\nbinary.txt\na.txt\nb.txt\n")
    put("long_ok.txt", "x" * 255)
    put("long_bad.txt", "x" * 256)
    put("long_manifest.txt", "long_bad.txt\n")
    put("path_too_long.txt", "x" * 512 + "\n")
    put("empty_manifest.txt", "")
    put("miss_only.txt", "missing.txt\n")
    put("lf.txt", "a.txt\nb.txt\n")
    put("bom_crlf.txt", b"\xef\xbb\xbfa.txt\r\nb.txt\r\n")
    first = "1\nvalid.txt\n"
    good_query = "2\nsolar\n5\n"
    good_match = "Top 1 of 1 matches"
    failure = "Build failed; previous index kept."

    case("Before loading, unsupported menu input, then valid search",
         "2\n3\n4\n7\nabc\n1.5\n-1\n" + first + good_query + "0\n",
         ["Load a collection or saved index first.", "Invalid menu choice.", good_match],
         lambda s: s.count("Load a collection or saved index first.") == 3 and s.count("Invalid menu choice.") == 4)
    case("Mixed manifest with missing, non-text, empty and duplicate entries",
         "1\nmixed.txt\n3\n" + good_query + "0\n",
         ["Loaded: 3; skipped: 3; tokens: 5", "Not a plain-text document", "Document 1 | empty.txt |", good_match],
         lambda s: bool(re.search(r"Document 1 \| empty.txt \| [^\n]*total(?: terms)?[=: ]+0", s, re.I)))
    case("Missing manifest preserves active index", first + "1\nabsent.txt\n" + good_query + "0\n", [failure, good_match])
    case("Overlong path preserves active index", first + "1\npath_too_long.txt\n" + good_query + "0\n", [failure, good_match])
    case("Empty manifest and all-missing collection are safe",
         "1\nempty_manifest.txt\n" + good_query + "1\nmiss_only.txt\n" + good_query + first + good_query + "0\n",
         ["Loaded: 0; skipped: 0; tokens: 0", "Loaded: 0; skipped: 1; tokens: 0", "No matching documents.", good_match],
         lambda s: s.count("No matching documents.") == 2)
    case("UTF-8 BOM and CRLF match LF manifest",
         "1\nlf.txt\n" + good_query + "1\nbom_crlf.txt\n" + good_query + "0\n",
         ["Loaded: 2; skipped: 0; tokens: 5", good_match],
         lambda s: s.count("Loaded: 2; skipped: 0; tokens: 5") == 2 and s.count(good_match) == 2)
    case("Whitespace, punctuation, case, duplicate terms", first + "2\n  SOLAR,   energy solar!\n5\n0\n",
         ["Top 2 of 2 matches", "Distinct query terms: 2", "Document 0 | score=3", "Document 1 | score=1"])
    case("Blank, spaces and punctuation-only queries", first + "2\n\n2\n   \n2\n!!!\n" + good_query + "0\n",
         ["Empty query:", good_match], lambda s: s.count("Empty query:") == 3)
    case("Absent-only and mixed absent/present query", first + "2\nnonexistentzz\n5\n2\nnonexistentzz solar\n5\n0\n",
         ["No matching documents.", good_match, "Term nonexistentzz | matching documents=0 | total occurrences=0", "score=2"])
    case("Bad K and K above match count", first + "2\nsolar\n0\n-1\n2.5\n2147483648\n99\n0\n",
         ["Invalid K.", good_match], lambda s: s.count("Invalid K.") == 4)
    case("Overlong menu/query lines and recovery",
         "9" * 4200 + "\n" + first + "2\n" + "z" * 4200 + "\n" + good_query + "0\n",
         ["Invalid menu choice.", "Query missing or too long.", good_match])
    case("Query token length 255 and 256 bytes", first + "2\n" + "x" * 255 + "\n5\n2\n" + "x" * 256 + "\n" + good_query + "0\n",
         ["No matching documents.", "Cannot tokenize query.", good_match])
    put("long_good_manifest.txt", "long_ok.txt\n")
    case("Document token length 255 and 256 bytes",
         "1\nlong_good_manifest.txt\n1\nlong_manifest.txt\n2\n" + "x" * 255 + "\n5\n0\n",
         ["Loaded: 1; skipped: 0; tokens: 1", failure, good_match])
    (work / "many").mkdir()
    paths = []
    for i in range(1001):
        name = f"many/{i}.txt"
        put(name, "solar" if i == 999 else "")
        paths.append(name)
    put("max.txt", "\n".join(paths[:1000]) + "\n")
    put("over_max.txt", "\n".join(paths) + "\n")
    case("Exactly 1000 entries then rejected 1001 entries",
         "1\nmax.txt\n1\nover_max.txt\n" + good_query + "0\n",
         ["Loaded: 1000; skipped: 0; tokens: 1", failure, "1000-file limit", "Document 999 | score=1"])
    (work / "summary.csv").mkdir()
    case("CSV destination is a directory", first + "4\n" + good_query + "0\n", ["Export failed.", good_match])
    (work / "summary.csv").rmdir()
    case("Cannot save to missing directory", first + "5\nno-folder/index.snapshot\n" + good_query + "0\n",
         ["Save failed.", good_match])
    restored = "Index restored; original documents were not read."
    wind_query = "2\nwind\n5\n"
    new_result = "Document 0 | score=3 | matched query terms=1 | changed.txt"
    no_match = "No matching documents."

    def checks_replacement(output):
        sections = output.split(restored)
        return (
            output.count("Index saved.") == 2
            and len(sections) == 3
            and "Document 0 | score=2 | matched query terms=1 | a.txt" in sections[1]
            and new_result in sections[2]
            and no_match in sections[2]
        )

    case("Overwrite a snapshot with a different collection, then restore",
         first + "5\nvalid.snapshot\n6\nvalid.snapshot\n" + good_query
         + "1\nreplacement.txt\n5\nvalid.snapshot\n"
         + first + "6\nvalid.snapshot\n" + wind_query + good_query + "0\n",
         ["Index saved.", restored, new_result, no_match], checks_replacement)
    case("Fresh process restores the replacement snapshot",
         "6\nvalid.snapshot\n" + wind_query + good_query + "0\n",
         [restored, good_match, new_result, no_match])
    bad_snapshots = ("bad-signature", "truncated", "bad-token-count",
                     "duplicate-posting", "out-of-range-id")
    load_failure = "Load failed; previous index kept."
    case("Reject snapshot missing", first + "6\nmissing.snapshot\n" + good_query + "0\n",
         [load_failure, good_match])
    try:
        snapshot = (work / "valid.snapshot").read_text().splitlines()
        counts = list(map(int, snapshot[1].split()))
        if snapshot[0] != "IRINDEX 1" or len(counts) != 5:
            raise ValueError("Unexpected snapshot header or counts")
        term_index = 2 + counts[0] + counts[1]
        first_posting = snapshot[term_index + 1]
        int(first_posting.split()[0])
    except (OSError, ValueError, IndexError) as error:
        reason = f"Could not prepare corrupt snapshots: {error}"
        transcript.append(reason)
        rows.extend((f"Reject snapshot {name}", "SKIP", load_failure, reason)
                    for name in bad_snapshots)
    else:
        counts[2] += 1
        corrupted = {
            "bad-signature": ["BAD", *snapshot[1:]],
            "truncated": snapshot[:-1],
            "bad-token-count": [snapshot[0], " ".join(map(str, counts)), *snapshot[2:]],
            "duplicate-posting": snapshot[:term_index+2] + [first_posting] + snapshot[term_index+2:],
            "out-of-range-id": snapshot[:term_index+1] + [f"{counts[1]} 1"] + snapshot[term_index+2:],
        }
        for name, lines in corrupted.items():
            put(name + ".snapshot", "\n".join(lines) + "\n")
            case(f"Reject snapshot {name}", first + f"6\n{name}.snapshot\n" + good_query + "0\n",
                 [load_failure, good_match])
    case("Repeated load, invalid restore, query and EOF",
         (first + good_query + "6\nmissing.snapshot\n") * 30,
         [good_match, "Load failed; previous index kept."],
         lambda s: s.count(good_match) == 30 and s.count("Load failed; previous index kept.") == 30)

with (args.output / "part8_results.csv").open("w", newline="", encoding="utf-8") as file:
    writer = csv.writer(file)
    writer.writerow(("case", "result", "expected_output", "actual_status"))
    writer.writerows(rows)
(args.output / "part8_transcript.txt").write_text("\n".join(transcript), encoding="utf-8")
passed = sum(status == "PASS" for _, status, _, _ in rows)
print(f"{passed}/{len(rows)} cases passed")
raise SystemExit(passed != len(rows))
