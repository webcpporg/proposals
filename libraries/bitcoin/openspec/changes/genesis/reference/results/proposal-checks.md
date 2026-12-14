# Repository checks

The base of the local checkout is webcpporg/proposals at
1eae5bb5a8895d47b23b785764022909ea95c87b. The following checks reproduce
the repository workflow with OpenSpec 1.10.0, starting in that checkout.

```sh
set -e
for root in organization libraries/*; do
  [ -d "$root/openspec" ] || continue
  (cd "$root" && openspec validate --all --strict --no-interactive)
done
python3 tools/proposals.py readme
python3 tools/proposals.py check
python3 tools/proposals_test.py
```

The index gains a single draft row for bitcoin. The local checks cover the
proposal format. They do not publish a pull request or validate a parent pin migration.

Recorded outcome for this draft: 45 OpenSpec items across 21 roots passed,
including change/genesis in libraries/bitcoin. The index checker reported
50 proposals and zero problems. All 18 tests of the proposals tool passed.
