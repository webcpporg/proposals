# Reproducing the vendor-container comparison

Run from this directory on Linux with GCC and Python 3.8 or later. Set `BOOST_ROOT` to a directory containing `boost/version.hpp` from Boost 1.93.0. The runner does not download dependencies or change the saved samples. It writes the executable and fresh measurements to a new sibling directory. Choose an allowed CPU or omit the affinity setting.

```sh
BOOST_ROOT=/path/to/boost_1_93_0 CPU=3 bash run.sh
python3 summarize.py < samples.csv | cmp - summary.csv
```

The original C++20 run used the following modular headers from tag `boost-1.92.0`. The current C++23 runner checks for Boost 1.93.0 and verifies result checksums. It uses a GNU compiler barrier. The exact shuffled order may vary across standard libraries.

| boostorg repository | Commit |
| --- | --- |
| container | `f74270de43714edccf17b33eca454348d47402b7` |
| assert | `fc2a476cc7d9f42b65ec104e90d24bfd6290efdc` |
| config | `115e718e0fd72329e69fc776dac99811385d6f77` |
| intrusive | `b089da5af88981d6e87392680b0b68fd30be0b12` |
| move | `b1ecb39a75ed2de17c23c46a005ac79f59a528ca` |

With the same modules checked out at `boost-1.93.0` under a common parent, the equivalent command in Bash is as follows.

```bash
CPU=3 bash run.sh -I/path/to/modules/{container,assert,config,intrusive,move}/include
```
