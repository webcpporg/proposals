# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Generate the reader tables from the checked-in measurement files."""

import argparse
import csv
from decimal import Decimal, ROUND_HALF_UP
from pathlib import Path
from statistics import median

BENCH = Path(__file__).resolve().parent
DATA = BENCH.parents[1] / "measurements"
CASES = {"datagram": ("Ping", 11), "metadata": ("Metadata", 11),
         "depth48": ("48 arrays", 49), "keys256": ("256 keys", 513)}
PEERS = [("WebCPP", "webcpp_index", "webcpp_dom"),
         ("libtorrent", "lt_index", "lt_index_to_dom"),
         ("fbdtemme", "temme_index", "temme_dom")]


def read(name, *keys):
    with (DATA / name).open(encoding="utf-8", newline="") as stream:
        rows = list(csv.DictReader(stream))
    result = {tuple(row[k] for k in keys): row for row in rows}
    if len(result) != len(rows):
        raise ValueError(f"Duplicate key in {name}")
    return result


def us(row, key="median_ns"):
    return str((Decimal(row[key]) / 1000).quantize(Decimal("0.001"), rounding=ROUND_HALF_UP))


def tables():
    native = read("native.csv", "case", "operation")
    node = read("webtorrent-timing.csv", "case")
    heap = read("webtorrent-retention.csv", "case")
    record = int(read("sizes.csv", "type")["index_record",]["bytes"])
    columns = ["Input", "Library", "Time (µs)", "Docs/s", "Peak (B)", "Calls"]
    result = {"views": [columns], "dom": [columns],
              "fixed": [["Input", "Records", "Workspace (B)", "Time (µs)", "Peak (B)", "Calls"]],
              "node": [["Input", "Bytes", "Median (µs)", "p95 (µs)", "Retained B/tree"]]}
    for case, (label, tokens) in CASES.items():
        fixed = native[case, "webcpp_index_fixed"]
        size = int(fixed["bytes"])
        name = f"{label} ({size:,} B)"
        for peer, index, dom in PEERS:
            for section, op in (("views", index), ("dom", dom)):
                row = native[case, op]
                if int(row["bytes"]) != size:
                    raise ValueError(f"Inconsistent input sizes for {case}")
                result[section].append([name, peer, us(row), f"{Decimal(row['ops_s']):,.0f}",
                                        f"{int(row['peak_requested_bytes']):,}", row["new_calls"]])
        result["fixed"].append([name, str(tokens), f"{tokens * record:,}", us(fixed),
                                fixed["peak_requested_bytes"], fixed["new_calls"]])
        timing, retention = node[case,], heap[case,]
        if int(timing["bytes"]) != size or int(retention["bytes"]) != size:
            raise ValueError(f"Node input size differs for {case}")
        result["node"].append([
            {"datagram": "KRPC ping", "depth48": "48 nested arrays"}.get(case, label),
            f"{size:,}", us(timing), us(timing, "p95_ns"),
            f"{Decimal(retention['retained_B']):,.1f}"])
    changes = read("optimization.csv", "case", "operation")
    result["changes"] = [["Input", "Reader", "Before (µs)", "After (µs)",
                          "Peak before (B)", "Peak after (B)", "Calls before", "Calls after"]]
    repeat = read("repeat.csv", "case", "operation")
    if changes.keys() != repeat.keys():
        raise ValueError("The repeat must cover the same cases and operations")
    for (case, op), row in changes.items():
        current = native[case, op]
        if (current["new_calls"], current["peak_requested_bytes"],
                current["bytes"], current["batch"]) != (
                row["after_calls"], row["after_peak_B"], row["bytes"], row["batch"]):
            raise ValueError(f"Different fixtures or heap measurements for {case}, {op}")
        second = repeat[case, op]
        fields = ("bytes", "batch", "before_calls", "before_peak_B", "after_calls", "after_peak_B")
        if any(row[key] != second[key] for key in fields):
            raise ValueError(f"Repeat differs in fixtures or heap measurements for {case}, {op}")
        for run, count in ((row, 10), (second, 30)):
            for version in ("before", "after"):
                times = [Decimal(run[f"{version}_{i}_ns"]) for i in range(1, count + 1)]
                if median(times) != Decimal(run[f"{version}_ns"]):
                    raise ValueError(f"Wrong {version} median for {case}, {op} in {count} rounds")
    for op, reader in [("webcpp_dom", "DOM"), ("webcpp_index", "View"),
                       ("webcpp_index_fixed", "Fixed view"), ("webcpp_stream_dom", "Stream 64 B")]:
        for case, (label, _) in CASES.items():
            row = changes[case, op]
            result["changes"].append([label, reader, us(row, "before_ns"), us(row, "after_ns"),
                                      f"{int(row['before_peak_B']):,}",
                                      f"{int(row['after_peak_B']):,}",
                                      row["before_calls"], row["after_calls"]])
    workloads = read("workloads/native.csv", "case", "operation")
    result["chunks"] = [["Fragment (B)", "Writes", "Time (µs)", "p95 (µs)", "Peak (B)", "Calls"]]
    for chunk in (16, 64, 256, 1024, 4096, 16384, 65536):
        row = workloads["metadata", f"stream_{chunk}"]
        size = int(row["bytes"])
        if size != int(native["metadata", "webcpp_stream_dom"]["bytes"]):
            raise ValueError("Unexpected streaming input size")
        result["chunks"].append([f"{chunk:,}", f"{(size + chunk - 1) // chunk:,}", us(row),
                                 us(row, "p95_ns"),
                                 f"{int(row['peak_requested_bytes']):,}", row["new_calls"]])
    result["select"] = [["Input", "Reader", "Time (µs)", "p95 (µs)", "Peak (B)", "Calls"]]
    for case in ("datagram", "metadata", "keys256"):
        for op, label in (("parse_view_at", "Index + lookup"), ("find_view", "Find field")):
            row = workloads[case, op]
            if row["bytes"] != native[case, "webcpp_index"]["bytes"]:
                raise ValueError("Unexpected lookup input size")
            result["select"].append([CASES[case][0], label, us(row), us(row, "p95_ns"),
                                     f"{int(row['peak_requested_bytes']):,}", row["new_calls"]])
    return result


def render(rows, adoc):
    labels, *body = rows
    text_cols = 2 if labels[1] in ("Library", "Reader") else 1
    numbers = len(labels) - text_cols
    if adoc:
        widths = ["28"] + (["19"] if text_cols == 2 else []) + [">15"] * numbers
        lines = [f'[cols="{",".join(widths)}",options="header"]', "|==="]
        lines += ["|" + " |".join(row) for row in rows]
        lines += ["|==="]
    else:
        rule = ["---"] * text_cols + ["---:"] * numbers
        lines = ["| " + " | ".join(row) + " |" for row in [labels, rule, *body]]
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    data = tables()
    for path, names in [(BENCH.parent / "doc/benchmarks.adoc",
                         ("views", "dom", "fixed", "chunks", "select", "node")),
                        (BENCH / "OPTIMIZATION.md", ("changes",)),
                        (BENCH / "README.md", ("views", "dom", "fixed", "chunks", "select")),
                        (BENCH / "WEBTORRENT.md", ("node",))]:
        old = text = path.read_text(encoding="utf-8")
        adoc = path.suffix == ".adoc"
        for name in names:
            start, stop = (f"// {s} {name}" if adoc else f"<!-- {s} {name} -->"
                           for s in ["begin", "end"])
            before, tail = text.split(start)
            _, after = tail.split(stop)
            text = before + start + "\n" + render(data[name], adoc) + "\n" + stop + after
        if text != old:
            if args.check:
                raise SystemExit(f"Stale table in {path.name}")
            path.write_text(text, encoding="utf-8")


if __name__ == "__main__":
    main()
