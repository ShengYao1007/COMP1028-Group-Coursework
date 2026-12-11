"""Run comparative search timings and assess a reproducible Cranfield subset."""
from pathlib import Path
from collections import defaultdict
import argparse
import csv
import hashlib
import json
import os
import platform
import re
import statistics as stats
import subprocess
import tarfile
import tempfile

here = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--software", type=Path, default=here.parent / "Software")
parser.add_argument("--output", type=Path, help="new results directory (default: a fresh temporary directory)")
parser.add_argument("--cranfield-archive", type=Path, required=True)
parser.add_argument("--skip-timing", action="store_true", help="reproduce only the Cranfield validation")
args = parser.parse_args()
if args.output is None:
    args.output = Path(tempfile.mkdtemp(prefix='comp1028-benchmark-results-'))
else:
    try:
        args.output.mkdir(parents=True)
    except FileExistsError:
        parser.error(f"{args.output} already exists. Choose a fresh --output directory.")
print(f"Results directory: {args.output.resolve()}", flush=True)
software = args.software.resolve()
flags = ["-std=c11", "-O2", "-D_DARWIN_C_SOURCE", "-DNDEBUG"]
compiler = os.environ.get("CC", "clang")
cranfield_md5 = "1730f7be572d95a5a4b56c59a7b900a5"

plans = [
    ("Twenty Newsgroups", "manifest.txt", 140, [
        ("single", "computer"), ("common", "the"), ("selective", "solar"),
        ("multiple", "solar energy"), ("no_match", "nonexistentzzcomp1028"),
        ("punctuation", "solar-energy"), ("repetition", "energy energy"),
        ("mixed_absent", "nonexistentzzcomp1028 energy"),
    ]),
    ("BBCSport", "manifest_bbcsport.txt", 737, [
        ("single", "tennis"), ("common", "the"), ("selective", "wimbledon"),
        ("multiple", "tennis wimbledon"), ("no_match", "nonexistentzzcomp1028"),
        ("punctuation", "tennis-wimbledon"), ("repetition", "tennis tennis"),
        ("mixed_absent", "nonexistentzzcomp1028 tennis"),
    ]),
]

def write_csv(name, columns, rows):
    with (args.output / name).open("w", newline="", encoding="utf-8") as output:
        writer = csv.writer(output)
        writer.writerow(columns)
        writer.writerows(rows)

def benchmark_rows(output, label):
    return [line.split(",")[1:] for line in output.splitlines() if line.startswith(label + ",")]

def records_in(text):
    for match in re.finditer(r"(?ms)^\.I (\d+)\s*\n(.*?)(?=^\.I \d+|\Z)", text):
        sections = {}
        for field in re.finditer(r"(?ms)^\.([A-Z])\s*\n(.*?)(?=^\.[A-Z]\s*$|\Z)", match[2]):
            sections[field[1]] = " ".join(field[2].split())
        yield (int(match[1]), sections)

def cranfield(binary, work):
    assert hashlib.md5(args.cranfield_archive.read_bytes()).hexdigest() == cranfield_md5
    with tarfile.open(args.cranfield_archive, "r:gz") as archive:
        raw = {name: archive.extractfile(name).read().decode("utf-8")
               for name in ("cran.all.1400", "cran.qry", "cranqrel")}
    documents = sorted(records_in(raw["cran.all.1400"]))
    questions = list(records_in(raw["cran.qry"]))
    assert len(documents) == 1400 and len(questions) == 225
    subset = documents[:1000]
    ids = [number for number, _ in subset]
    assert ids == list(range(1, 1001))
    assert all("W" in fields for _, fields in subset) and all(fields.get("W") for _, fields in questions)

    relevance = defaultdict(set)
    filtered = []
    id_set = set(ids)
    qrels = [tuple(map(int, line.split())) for line in raw["cranqrel"].splitlines() if line.strip()]
    assert len(qrels) == 1837 and {qid for qid, _, _ in qrels} <= set(range(1, 226))
    for qid, did, grade in qrels:
        if did in id_set and 1 <= grade <= 4:
            relevance[qid].add(did)
            filtered.append((qid, did, grade))
    write_csv("cranfield_qrels.csv", ["query_id", "cranfield_document_id", "original_relevance_grade"], filtered)

    corpus = work / "cranfield"
    corpus.mkdir()
    manifests = []
    for number, fields in subset:
        relative = f"{number:04d}.txt"
        (corpus / relative).write_text(fields.get("T", "") + "\n" + fields["W"], encoding="utf-8")
        manifests.append(relative)
    manifest = corpus / "manifest.txt"
    manifest.write_text("\n".join(manifests) + "\n", encoding="utf-8")
    out = run(binary, "rank", manifest, 1000, [fields["W"] for _, fields in questions], software)
    build, = benchmark_rows(out, "build")
    assert [int(v) for v in build[1:3]] == [1000, 0]
    ranked = {int(i) + 1: [ids[int(item)] for item in values] for i, *values in benchmark_rows(out, "rank")}
    assert len(ranked) == 225 and all(len(values) == len(set(values)) for values in ranked.values())

    per_query = []
    for qid, (raw_id, fields) in enumerate(questions, 1):
        related = relevance[qid]
        found = ranked[qid]
        p5 = sum(item in related for item in found[:5])
        p10 = sum(item in related for item in found[:10])
        first = next((r for r, item in enumerate(found, 1) if item in related), None)
        reciprocal = 1 / first if first else 0.0
        per_query.append((
            qid, raw_id, fields["W"], len(related), len(found), first,
            p5 / 5 if related else None, p5 / len(related) if related else None,
            p10 / 10 if related else None, p10 / len(related) if related else None,
            reciprocal if related else None, " ".join(map(str, found)),
        ))
    write_csv("cranfield_metrics.csv", [
        "query_id", "original_query_marker", "query", "relevant_in_subset", "returned",
        "first_relevant_rank", "precision_at_5", "recall_at_5", "precision_at_10",
        "recall_at_10", "reciprocal_rank", "ranked_cranfield_ids",
    ], per_query)
    eligible = [row for row in per_query if row[3]]
    return {
        "documents": len(ids), "document_id_range": [ids[0], ids[-1]],
        "queries_run": len(questions), "queries_in_macro_average": len(eligible),
        "positive_qrels_in_subset": len(filtered),
        "empty_title_and_abstract_ids": [number for number, fields in subset if not fields.get("T") and not fields.get("W")],
        **{name: stats.mean(row[i] for row in eligible)
           for i, name in enumerate(("precision_at_5", "recall_at_5", "precision_at_10", "recall_at_10", "mrr"), 6)},
    }

def run(binary, mode, manifest, k, queries, cwd):
    return subprocess.run([binary, mode, manifest, str(k), *queries], cwd=cwd,
                          check=True, capture_output=True, text=True, timeout=120).stdout

metadata = {
    "platform": platform.platform(), "compiler": subprocess.check_output([compiler, "--version"], text=True).splitlines()[0],
    "flags": flags,
    "source_sha256": {file.name: hashlib.sha256(file.read_bytes()).hexdigest() for file in sorted((software / "src").iterdir()) if file.suffix in (".c", ".h")},
    "cranfield_archive_md5": cranfield_md5,
    "build": [], "search_comparison": [],
}
with tempfile.TemporaryDirectory(prefix="comp1028-benchmark-") as temporary:
    work = Path(temporary)
    binary = work / "benchmark"
    sources = sorted(p for p in (software / "src").glob("*.c") if p.name != "main.c")
    subprocess.run([compiler, *flags, "-I", str(software / "src"), str(here / "benchmark.c"),
                    *map(str, sources), "-o", str(binary)], check=True)
    raw = []
    summaries = []
    processes = []
    if not args.skip_timing:
        for corpus, manifest, expected, queries in plans:
            selected = [q for _, q in queries]
            for round in range(1, 4):
                out = run(binary, "build", manifest, 5, [], software)
                data, = benchmark_rows(out, "build")
                peak, = benchmark_rows(out, "peak_bytes")
                assert (int(data[1]), int(data[2])) == (expected, 0)
                metadata["build"].append(dict(corpus=corpus, round=round, build_ms=float(data[0]), documents=int(data[1]),
                                                tokens=int(data[3]), unique_terms=int(data[4]), postings=int(data[5]),
                                                peak_bytes=int(peak[0])))
            out = run(binary, "indexed", manifest, 5, selected, software)
            peak, = benchmark_rows(out, "peak_bytes")
            processes.append(dict(corpus=corpus, build_plus_indexed_search_peak_bytes=int(peak[0])))
            out = run(binary, "compare", manifest, 5, selected, software)
            samples = defaultdict(list)
            for q, method, round, count, elapsed, maximum, matches in benchmark_rows(out, "query"):
                category, text = queries[int(q)]
                sample = (int(count), float(elapsed), float(maximum), int(matches))
                samples[(int(q), method)].append(sample)
                raw.append((corpus, expected, category, text, 5, method, round, *sample, "PASS"))
            assert len(samples) == len(queries) * 2
            for method in ("indexed", "linear"):
                all_samples = []
                worst_query = None
                biggest = 0.0
                for i, (category, text) in enumerate(queries):
                    per_query = samples[(i, method)]
                    assert len(per_query) == 5 and len({item[3] for item in per_query}) == 1
                    all_samples.extend(per_query)
                    count = sum(item[0] for item in per_query)
                    elapsed = sum(item[1] for item in per_query)
                    maximum = max(item[2] for item in per_query)
                    summaries.append((corpus, category, text, method, 5, per_query[0][3],
                                      elapsed / count, max(item[2] for item in per_query),
                                      stats.median(item[1]/item[0] for item in per_query), "PASS"))
                    if maximum > biggest:
                        biggest, worst_query = maximum, text
                count = sum(item[0] for item in all_samples)
                elapsed = sum(item[1] for item in all_samples)
                metadata["search_comparison"].append(dict(corpus=corpus, method=method, queries=len(queries),
                    repetitions=count, mean_us=elapsed / count, qps=1e6 * count / elapsed,
                    maximum_observed_us=biggest, maximum_query=worst_query))
        write_csv("timing_record.csv", [
            "corpus", "documents", "query_category", "query", "top_k", "method", "round", "repetitions",
            "batch_wall_us", "max_single_wall_us", "matching_documents", "equivalence",
        ], raw)
        write_csv("timing_by_query.csv", [
            "corpus", "query_category", "query", "method", "top_k", "matching_documents", "mean_wall_us",
            "max_single_wall_us", "median_round_mean_us", "equivalence",
        ], summaries)
        metadata["process_peak_memory"] = processes
    metadata["cranfield"] = cranfield(binary, work)

(args.output / "benchmark_summary.json").write_text(json.dumps(metadata, indent=2) + "\n", encoding="utf-8")
print(json.dumps(metadata, indent=2))
