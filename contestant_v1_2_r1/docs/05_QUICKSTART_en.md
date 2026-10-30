# Quick start

Requirements: GNU C++17 and Python 3.10+. No third-party Python packages.

```bash
make
./bin/solution < samples/sample.in > candidate.out
python3 tools/checker.py samples/sample.in candidate.out
python3 tools/check_suite.py ./bin/baseline --suite optimization --report report.json
```

Edit src/strategy.cpp to implement your optimizer. src/main.cpp reads stdin and
writes decisions in input order. include/strategy.hpp defines the interface;
include/metrics.hpp computes exact metrics and a 128-bit objective. The starter
selects fallback options only. The separate baseline uses three coordinate-descent
sweeps and is not exact.

For single-file submission, run `make submission`, then compile submission.cpp.
Regenerate it after editing the modules. The platform's official submission
instructions take precedence over these local examples.

There are 36 public practice cases and 16 public quality cases. samples/sample.in
duplicates practice case A01 and is not an additional independent test. Each input
has an example output and sanitized metadata. Any feasible output is accepted,
including a solution better than the target.

`tests/public_weights.json` contains the 16 quality weights, summing to 0.3.
Public quality contributes at most 15 out of 50 quality points; the hidden cases
contribute the other 35. Practice cases carry no weight in this quality score.
The checker does not calculate the complete 100-point contest score.

The local batch runner defaults to a 10-second timeout per file for debugging;
`--timeout` changes it. It is not a sandbox and does not enforce memory limits.
The proposed official limit is 2 seconds / 512 MiB, subject to the organizer's
final machine calibration. Python checking tools can need substantially more
memory than the submitted C++ program.

Read docs/01_PROBLEM_en.md for the complete task, format, constraints and score.
All parameters are synthetic and algorithms A/B/C are abstract. No actual codecs
or raw data files are needed. IDs are arbitrary; FallbackOptionId is an option ID
whose combination across objects is guaranteed feasible. It is not an index.
