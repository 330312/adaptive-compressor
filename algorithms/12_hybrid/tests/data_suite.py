"""Test version 12 on checked-in data using the repository's independent checkers."""
import argparse
import hashlib
import json
import platform
import re
import statistics
import subprocess
import sys
import time
from fractions import Fraction
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
VERSION = ROOT / "algorithms/12_hybrid"
sys.path.insert(0, str(ROOT / "contestant_v1_2_r1/tools"))
from common import load_cases, parse_output, evaluate
from checker import score


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--runs", type=int, default=3,
                        help="Runs per optimization/cohort input; others run once.")
    parser.add_argument("--timeout", type=float, default=2.0)
    args = parser.parse_args()
    if args.runs < 1 or args.timeout <= 0:
        parser.error("runs and timeout must be positive")
    local = VERSION / "local"
    outputs = ROOT / "data/local/v12_data_tests"
    results = VERSION / "results"
    for path in (local, outputs, results):
        path.mkdir(parents=True, exist_ok=True)
    source, executable = VERSION / "12.cpp", local / "solver.exe"
    source_hash = digest(source)
    command = ["g++", "-std=c++17", "-O2", "-Wall", "-Wextra",
               str(source), "-o", str(executable)]
    build = subprocess.run(command, capture_output=True, text=True, check=True)
    compiler = subprocess.check_output(["g++", "-dumpfullversion"], text=True).strip()
    print(f"Built v12 with GCC {compiler}; source SHA256 {source_hash}", flush=True)
    weights = {r["id"]: Fraction(r["quality_weight"]) for r in
               json.loads((ROOT / "data/official/public_weights.json").read_text())}
    inputs = sorted(p for p in (ROOT / "data").rglob("*.in")
                    if "local" not in p.relative_to(ROOT / "data").parts)
    rows, input_rows = [], []
    for inp in inputs:
        relative = inp.relative_to(ROOT).as_posix()
        official = "official" in inp.relative_to(ROOT / "data").parts
        cohort = inp.parent.name == "cohort"
        optimization = official and inp.parent.name == "optimization"
        group = ("official_optimization" if optimization else
                 "official_practice" if official and inp.parent.name == "practice" else
                 "official_sample_copy" if official else "cohort" if cohort else "legacy")
        flags = ["--search-ms", "1800", "--beam-ms", "400", "--stats"]
        if official or cohort:
            flags.insert(0, "--fallback-input")
        metadata = json.loads(inp.with_suffix(".json").read_text()) if inp.with_suffix(".json").exists() else {}
        cases = list(load_cases(inp)) if official or cohort else None
        reference = None
        if inp.with_suffix(".out").exists():
            if cases is not None:
                reference = [str(evaluate(c, x)[0]) for c, x in
                             parse_output(inp.with_suffix(".out"), iter(cases))]
            else:
                reference = [r["cost"] for r in legacy_check(inp, inp.with_suffix(".out"))["cases"]]
        input_rows.append(dict(input=relative, sha256=digest(inp), group=group,
                               reference_J=reference))
        repetitions = args.runs if optimization or cohort else 1
        for run_id in range(1, repetitions + 1):
            name = relative.replace("/", "__") + f".r{run_id}"
            output = outputs / (name + ".out")
            stderr_file = outputs / (name + ".stderr.txt")
            row = dict(input=relative, group=group, run=run_id, valid=False,
                       flags=flags, output=output.relative_to(ROOT).as_posix())
            started = time.perf_counter()
            try:
                with inp.open("rb") as fi, output.open("wb") as fo:
                    process = subprocess.run([str(executable), *flags], stdin=fi,
                                             stdout=fo, stderr=subprocess.PIPE,
                                             timeout=args.timeout)
                row["elapsed_ms"] = round((time.perf_counter() - started) * 1000, 3)
                stderr_file.write_bytes(process.stderr)
                row["stats"] = dict(re.findall(r"([A-Za-z_]+)=([^\s]+)",
                                               process.stderr.decode(errors="replace")))
                if process.returncode:
                    raise ValueError(f"exit {process.returncode}: " +
                                     process.stderr.decode(errors="replace"))
                if cases is not None:
                    measurements = []
                    for c, choices in parse_output(output, iter(cases)):
                        key = evaluate(c, choices)
                        fallback = [o.fallback for o in c.objects]
                        baseline = evaluate(c, fallback)
                        if key > baseline:
                            raise ValueError("output worse than fallback by full tie order")
                        measurements.append(dict(J=str(key[0]), stored_bytes=str(key[1]),
                                                 compress_ns=str(key[2]), restore_ns=str(key[3]),
                                                 capacity_slack=str(c.capacity-key[1]),
                                                 time_slack=str(c.budget-key[2]),
                                                 fallback_J=str(baseline[0])))
                else:
                    checked = legacy_check(inp, output)
                    measurements = [dict(J=r["cost"], capacity_slack=r["capacitySlack"],
                                         time_slack=r["timeSlack"]) for r in checked["cases"]]
                row.update(valid=True, cases=measurements, reference_J=reference)
                if len(measurements) == 1 and metadata:
                    j = int(measurements[0]["J"])
                    row.update(Jbase=metadata["Jbase"], Jtarget=metadata["Jtarget"],
                               target_status=metadata["target_status"],
                               at_or_below_target=j <= int(metadata["Jtarget"]))
                    ratio = score(j, int(metadata["Jbase"]), int(metadata["Jtarget"]))
                    row.update(ratio_exact=str(ratio), ratio=float(ratio))
                    if optimization:
                        points = 50 * weights[inp.stem] * ratio
                        row.update(points_exact=str(points), points=float(points))
            except subprocess.TimeoutExpired as exc:
                row.update(error=f"external timeout {args.timeout}s", timed_out=True,
                           elapsed_ms=round((time.perf_counter()-started)*1000, 3))
                stderr_file.write_bytes(exc.stderr or b"")
            except (OSError, ValueError, subprocess.CalledProcessError) as exc:
                row["valid"] = False
                row["error"] = str(exc)
                row.setdefault("elapsed_ms", round((time.perf_counter()-started)*1000, 3))
            rows.append(row)
            print(f"{group} {inp.stem} r{run_id}: "
                  f"{'PASS' if row['valid'] else 'FAIL'} {row['elapsed_ms']}ms "
                  f"J={row.get('cases', [{}])[0].get('J', '-')} "
                  f"{row.get('error', '')}", flush=True)
            (local / "12_data_progress.json").write_text(
                json.dumps(rows, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    assert digest(source) == source_hash, "source changed during testing"
    groups = {}
    for group in sorted({r["group"] for r in rows}):
        selected = [r for r in rows if r["group"] == group]
        groups[group] = dict(inputs=len({r["input"] for r in selected}),
                             runs=len(selected), valid=sum(r["valid"] for r in selected),
                             timeouts=sum(r.get("timed_out", False) for r in selected),
                             max_ms=max(r["elapsed_ms"] for r in selected))
        with_targets = [r for r in selected if "at_or_below_target" in r]
        if with_targets:
            groups[group]["at_or_below_target_runs"] = sum(r["at_or_below_target"] for r in with_targets)
    scores = []
    for run_id in range(1, args.runs + 1):
        points = sum((Fraction(r.get("points_exact", "0")) for r in rows
                      if r["group"] == "official_optimization" and r["run"] == run_id), Fraction(0))
        scores.append(dict(run=run_id, points_out_of_15=float(points), exact=str(points)))
    summary = dict(input_files=len(inputs),
                   unique_input_contents=len({r["sha256"] for r in input_rows}),
                   runs=len(rows), valid=sum(r["valid"] for r in rows),
                   timeouts=sum(r.get("timed_out", False) for r in rows),
                   max_ms=max(r["elapsed_ms"] for r in rows),
                   median_ms=statistics.median(r["elapsed_ms"] for r in rows),
                   groups=groups, public_scores=scores)
    report = dict(date="2026-10-30", platform=platform.platform(), python=platform.python_version(),
                  compiler=compiler, compile_command=command,
                  compiler_output=build.stdout+build.stderr, source_sha256=source_hash,
                  executable_sha256=digest(executable), timeout_seconds=args.timeout,
                  repetitions=args.runs, summary=summary, inputs=input_rows, cases=rows,
                  note="Serial runs on existing data; no parameter tuning. Wall time excludes checking. "
                       "Memory limit not enforced. Legacy inputs may exceed official ranges. "
                       "Public quality points are out of 15; no hidden score estimate.")
    (results / "12_data_checks.json").write_text(
        json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(summary, ensure_ascii=False, indent=2), flush=True)
    return int(any(not r["valid"] for r in rows))


def legacy_check(inp, output):
    run = subprocess.run(["node", str(ROOT / "generators/check.mjs"), str(inp), str(output)],
                         capture_output=True, text=True, check=True)
    report = json.loads(run.stdout)
    if not report.get("valid"):
        raise ValueError("legacy checker rejected")
    return report


if __name__ == "__main__":
    raise SystemExit(main())
