# Borrowed view measurements

Read the [benchmark chapter](../../source/doc/benchmarks.adoc) and its
[generated tables](../../source/doc/view-results.adoc). For new runs see
[the driver and prerequisites](experiments/README.md). Rebuild the tables
from this directory with Python 3.10 or newer. No compiler is needed to
verify the archive.

```sh
python3 -B measurements.py check
python3 -B measurements.py generate
```

The first command checks both the summary and the chapter against the raw
files without modifying them. The second updates those two derived files.
To archive a fresh run, review its environment and checks, replace the
three input CSV files with the ones in the run's `compact/` directory,
refresh the accompanying evidence and run both commands in reverse order.
Review the chapter's discussion against the new measurements.

| File | Interpretation |
|---|---|
| [samples.csv](samples.csv) | One row per build, input, operation, reader and seed. Each of the 31 block columns reports the total elapsed nanoseconds for the given loop count. Pair readers within the same block and seed. |
| [instructions.csv](instructions.csv) | Three Callgrind Ir observations per cell, with matching empty calls at each loop count. |
| [memory.csv](memory.csv) | Peak, live bytes, allocation calls and handle size from the separate heap executable. |
| [summary.csv](summary.csv) | 840 cells from four builds, ten inputs, three operations and seven reader configurations. |
| [environment.txt](environment.txt) | Machine, compiler versions, source and fixture digests from the timed study. |
| [acceptance.csv](acceptance.csv) | Recorded policy checks. Output agreed across all four executables. |
| [verify.txt](verify.txt), [cross.txt](cross.txt), [edge-automatic.txt](edge-automatic.txt) | Differential checks, peer acceptance and index boundaries. |
| [pmu.txt](pmu.txt) | Hardware counter availability. The study used instrumented guest instructions. |

The baseline is the read-only index at `474d172`. The optimized comparison
used the code committed as `f13b669` with an earlier line wrap in
`views/index.hpp`. The later API documentation change in `options.hpp`
separates the brief from the description. These formatting differences
affect file digests. The [native operation archive](../native/tables.md)
records a separate run with the formatted index header.
