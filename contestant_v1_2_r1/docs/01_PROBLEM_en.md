# Adaptive Compression Strategy Optimization for Multiple Data Types

Version v1.2-r1, 29 October 2026. Input protocol compatible with v1.1.

This is a discrete optimization challenge using abstract algorithms A, B and C
and synthetic performance parameters. You do not implement a compressor or load
raw business data. The input already supplies the outcome of every available option.
No algorithm is guaranteed to dominate another. DataType is metadata and creates
no additional hidden costs or constraints.

## Task

For each of N objects choose exactly one of its supplied options. An option has
zero, one or two stages. Zero stages means uncompressed (NONE). A two-stage option
uses two different algorithms; AB and BA are independent options.

For object i, let S_i be the selected final size, T_i the sum of its compression
times, and D_i the sum of its decompression times. For NONE, S_i is OriginalBytes
and T_i=D_i=0. Otherwise S_i is the output size of the last stage. Restore stages
execute in reverse order. Require:

`sum(S_i) <= Capacity`, `sum(T_i) <= CompressBudget`,
`D_i <= MaxRestoreLatency_i` for every object.

Minimize the exact integer objective:

`J = Wr*sum(Priority_i*AccessFrequency_i*D_i) + Wc*sum(T_i) + Ws*sum(S_i)`.

All designated FallbackOptionId options together form a feasible solution.
You may use this solution as a starting point; it is not necessarily optimal.

Capacity concerns final storage only, not intermediate buffers. Compression time
is summed over all stages and objects, with no parallel overlap or extra overhead.
The model does not account for queueing, IO or peak restore memory. AccessFrequency
is an access count over a common observation period. Sizes are bytes; times are ns.
Expansion and zero stage times are allowed. Compression ratio OriginalBytes/S_i and
bandwidth OriginalBytes/T_i are descriptive metrics, not additional objective terms.
Do not divide by zero when T_i=0. Do not multiply the standalone original-data
ratios of A and B to estimate AB: use the supplied stage results.

## Input

The first integer is Q, the number of cases. Each case starts with:

```text
N Capacity CompressBudget Wr Wc Ws
```

Each of the next N objects starts with:

```text
ObjectId DataType OriginalBytes AccessFrequency Priority MaxRestoreLatency OptionCount FallbackOptionId
```

Then read OptionCount options. Each option starts with:

```text
OptionId StageCount
```

followed by StageCount stage lines:

```text
AlgorithmId InputBytes OutputBytes CompressTimeNs DecompressTimeNs
```

There is no stage line for StageCount=0. Stage algorithm IDs are 1=A, 2=B, 3=C;
algorithm 0 must not occur on a stage line. Data types are 0=generic, 1=model,
2=image, 3=text/log, 4=cache and 5=structured. Input is whitespace-separated decimal
integers without comments.

| Field | Inclusive range |
|---|---|
| Q | 1..20 |
| N per case | 1..100000 |
| Sum of N per file | at most 200000 |
| OptionCount per object | 1..10 |
| Sum of option counts per file | at most 2000000 |
| ObjectId, OptionId, FallbackOptionId | 0..10^9 |
| DataType | 0..5 |
| OriginalBytes, stage input/output bytes | 1..10^12 |
| AccessFrequency | 0..10^9 |
| Priority | 1..100 |
| MaxRestoreLatency | 0..2*10^9 |
| Each stage compression/decompression time | 0..10^9 |
| Capacity | 0..10^17 |
| CompressBudget | 0..2*10^14 |
| Wr, Wc, Ws | 0..10^6, not all zero |
| StageCount | 0, 1 or 2 |

Object IDs are unique within a case. Option IDs are unique only within their
object; IDs need not be consecutive or sorted and are not array indices or
algorithm IDs. Every object has exactly one NONE option, whose ID need not be 0.
Each algorithm sequence occurs at most once per object: NONE, A, B, C, AB, AC,
BA, BC, CA, CB. Two-stage algorithms differ. The first input size equals the
original size and each stage output equals the following stage input.

All official inputs have valid structure. Some candidates can exceed their restore
limit and must not be selected. Every fallback is a supplied, restore-feasible
option and their combination satisfies both global budgets. Since sizes are
positive, the feasibility guarantee rules out Capacity=0 in an official case.

## Output

For each case, in order, print:

```text
Case #x:
ObjectId SelectedOptionId
... N object lines in input order ...
```

x starts at 1. No statistics or explanation may be printed to stdout. Unknown
IDs, missing/extra lines, wrong object order or any violated hard constraint
invalidate the case. The checker recomputes all metrics; it does not compare
your output byte-for-byte with an example output. A better-than-target feasible
solution is accepted.

## Integer safety

Resource sums fit signed 64-bit integers. The objective can reach
`2*10^31 + 10^23 + 2*10^20`, which fits signed 128-bit integers. Cast before the
first multiplication, for example:

```cpp
__int128 restoreCost = (__int128)Wr * priority * accessFrequency * restoreNs;
```

Casting an already-overflowed 64-bit product is incorrect. The supplied optional
C++ function interface is in include/strategy.hpp and includes ObjectiveWeights
and fallbackOptionId. Standard input/output is the submission interface.

## Sample

Input:

```text
1
2 1100 1000 1 1 1
1 4 1000 900000 10 1000 2 1
0 0
1 1
1 1000 700 100 20
2 3 800 1000 1 1000 3 2
0 0
2 1
2 800 400 200 50
3 2
1 800 600 100 20
2 600 250 300 70
```

One optimal output:

```text
Case #1:
1 1
2 2
```

The final size is 1100, compression time is 300 and J=180051400. Choosing option 3
for object 2 reduces storage but gives J=180091450, which is worse.

## Quality scoring and limits

There are 48 quality cases: 16 public and 32 hidden. Their quality weights sum to
1, with public weights summing to 0.3 and hidden weights to 0.7. The 36 additional
public practice cases carry no weight in this 48-case quality score.

For a feasible solution,
`R = clamp((Jbase-Juser)/(Jbase-Jtarget), 0, 1)`; infeasible outputs receive R=0.
Jbase is the supplied fallback cost. Each target has a feasible witness and may
be proven optimal or only best known; the status is recorded in public metadata.
All 48 quality cases have Jbase>Jtarget. A lower-than-target J receives full credit.

`Quality points = 50*sum(weight_i*R_i)`.
Compute using exact integers/rationals and round only for display. Public quality
points contribute at most 15; hidden quality points contribute at most 35. Public
weights are in tests/public_weights.json. Practice results do not change this score.
Rules for other contest score components will be specified by the organizer.
The local tools report quality points, not the complete 100-point contest score.

For equal J, compare total storage, total compression time, total unweighted restore
time, then the option ID vector in object input order, all ascending. This defines
solution ordering; it does not make a different feasible output invalid and does
not change the quality formula, which uses J only.

Proposed environment: GNU C++17, 2 seconds and 512 MiB per official input file,
including input/output; official quality files have Q=1. The organizer must announce
the final machine, compiler and limits before competition. CompressBudget is a
model constraint and differs from the program runtime limit. No network access
or answer hardcoding is allowed. Fix random seeds for reproducibility.

