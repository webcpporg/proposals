"""Run each codec entry point separately so the next measurement can proceed."""

import resource
import subprocess
import sys

resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
for line in sys.stdin:
    sample = line.rstrip("\n")
    print(sample)
    for mode in ("view", "dom"):
        result = subprocess.run(
            ["./probe-fbdtemme", mode, sample], capture_output=True, timeout=5, text=True
        )
        print(
            f"  {mode} status={result.returncode} stdout={result.stdout.strip()!r} "
            f"stderr={result.stderr.strip()!r}"
        )
