# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Join independently checked CUT-008 records to source cases in client order."""
from collections import Counter
from pathlib import Path
import re


def _selection(index):
    # Each tuple is a suite key, case selector, client action, verdict and related case.
    for height in (0, 2, 3, 15007, 49291, 180480, 926485, 987876, 1263442, 1414221):
        yield "BTC-S001", f"height-{height}", "block", "positive", ""
    for size in (0, 1, 16383, 16384, 16385, 32768, 32769, 65537, 131073):
        for piece in (16384, 32768, 65536, 131072):
            yield "BT2-S004", f"{size}-bytes-piece-{piece}", "file", "positive", ""
    for action in ("consistency", "inclusion", "subtreeconsistency", "subtreeinclusion"):
        group = (r for r in index.values() if r["protocol"] == "CT" and r["capability"] == action)
        for row in sorted(group, key=lambda r: Path(r["source_path"]).parts):
            verdict = "negative" if row["negative"] == "1" else "positive"
            yield row["suite_id"], "json", action, verdict, ""
    yield "BTC-S002", "benchmark-9001", "txids", "positive", ""
    for case in ("leaf", "leaf-copy", "one", "one-copy", "two", "two-copy", "adjacent",
                 "cross-pair", "singleton", "nine", "nine-plus-1", "nine-plus-3", "nine-plus-7"):
        yield "BTC-S003", case, "txids", "positive", ""
    for row in index.values():
        if row["source_path"].endswith(".torrent"):
            verdict = {"valid": "positive", "invalid": "negative", "incomplete": "incomplete"}
            yield row["suite_id"], "torrent", "metadata", verdict[row["expected"]], ""

    for key, action in (("MLS-S01", "math"), ("MLS-S02", "nodes"), ("MLS-S03", "change"),
                        ("MLS-S10", "root"), ("MLS-S09", "change"), ("MLS-S19", "change")):
        for n in range(int(index[key]["source_cases"])):
            if key == "MLS-S19" and n != 2:
                yield key, str(n), action, "excluded", f"duplicate MLS-S03/{n}"
            else:
                yield key, str(n), action, "positive", ""

    # Pytreexo adds a proof at index 3 and omits three deletion records.
    for key, sizes, rejected in (("UTR-S01", (4, 13, 14), 6), ("UTR-S04", (4, 14, 11), 7)):
        for action, size in zip(("insert", "verify", "delete"), sizes, strict=True):
            for n in range(size):
                related = ""
                if key == "UTR-S04" and (action != "verify" or n != 3):
                    peer = n - 1 if action == "verify" and n > 3 else n
                    related = f"UTR-S01/{action}-{peer}"
                verdict = "negative" if action == "verify" and n == rejected else "positive"
                yield key, f"{action}-{n}", action, verdict, related
        if key == "UTR-S01":
            for source, action in (("UTR-S02", "update"), ("UTR-S03", "cache")):
                for n in range(8):
                    yield source, str(n), action, "positive", ""
    for n in range(512):
        yield "UTR-RNG", f"0xC0FFEE-{n}", "cache", "differential", ""

    for row in index.values():
        if row["protocol"] == "MS-SMT":
            for n in range(int(row["cpp_records"])):
                verdict = "negative" if n >= int(row["positive"]) else "positive"
                related = "paired MSM-S10" if row["suite_id"] == "MSM-S09" else ""
                yield row["suite_id"], str(n), "tree", verdict, related


def _plan(rows):
    index = {r["suite_id"]: r for r in rows}
    counters = Counter()
    totals = Counter()
    for key, case, action, expected, peer in _selection(index):
        source = index["UTR-S01" if key == "UTR-RNG" else key]
        driver = source["driver"]
        totals[key, expected] += 1
        if expected == "excluded":
            ordinal, status = "", "excluded"
        else:
            counters[driver] += 1
            ordinal, status = str(counters[driver]), "pass"
        yield dict(scenario_id="CUT-008", protocol=source["protocol"], suite_id=key, case=case,
                   driver=driver, ordinal=ordinal, action=action, expected=expected,
                   related=peer, on=status, off=status)
    for key, source in index.items():
        for kind in ("positive", "negative", "incomplete", "excluded"):
            column = "excluded_cases" if kind == "excluded" else kind
            if totals[key, kind] != int(source[column]):
                raise ValueError(f"{key} {kind} count does not match the source inventory")


def vector_ledger(rows, enabled, disabled):
    if not enabled or enabled != disabled:
        raise ValueError("different profile inputs or actions across exception modes")
    stream = iter(enabled)
    records = []
    for entry in _plan(rows):
        digest = ""
        if entry["ordinal"]:
            actual = next(stream, None)
            if not actual or any(entry[k] != actual[k] for k in ("driver", "ordinal", "action")):
                raise ValueError(f"missing or reordered profile record {entry}")
            digest = actual["record_sha256"]
        records.append(dict(**entry, record_sha256=digest))
    if next(stream, None) is not None:
        raise ValueError("unconsumed profile records")
    validate_vectors(records, rows)
    return records


def validate_vectors(ledger, rows):
    digests = {}
    for row, expected in zip(ledger, _plan(rows), strict=True):
        if any(row.get(k) != v for k, v in expected.items()):
            raise ValueError(f"wrong result or label for {expected}")
        key = row["suite_id"] + "/" + row["case"]
        value = row.get("record_sha256", "")
        if key in digests or (bool(row["ordinal"]) != bool(re.fullmatch("[0-9a-f]{64}", value))):
            raise ValueError(f"invalid digest or duplicate vector {key}")
        if not row["ordinal"] and value:
            raise ValueError(f"digest for an excluded record {key}")
        if row["related"].startswith("UTR-") and digests.get(row["related"]) != value:
            raise ValueError(f"overlap mismatch for {key}")
        digests[key] = value
