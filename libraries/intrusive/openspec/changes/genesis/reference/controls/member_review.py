# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)


"""ELM-008. Match declared overloads to tests and reject missing evidence.

Run with Clang on x86-64 Linux and a completed controls/native_coverage.py
gcc directory. Only source declarations are counted. A template specialization
can exercise the definition without exercising every possible substitution.
"""

import argparse
from collections import defaultdict
import csv
import gzip
from io import StringIO
import json
import os
from pathlib import Path
import re
import subprocess

import native_coverage as coverage
from individual_review import code

ROOT = coverage.ROOT
OUTPUT = ROOT / "evidence/quality/members.csv"
METHODS = {"CXXMethodDecl", "CXXConstructorDecl", "CXXConversionDecl", "CXXDestructorDecl"}
RECORDS = {"CXXRecordDecl", "ClassTemplateSpecializationDecl",
           "ClassTemplatePartialSpecializationDecl"}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def visit(node, scope=(), header=""):
    """Follow written declarations, including cursor types exposed through aliases."""
    if node.get("isImplicit"):
        return
    loc = node.get("loc", {})
    header = loc.get("file", header)
    kind = node["kind"]
    name = node.get("name", "")
    children = node.get("inner", [])
    if kind == "NamespaceDecl":
        for child in children:
            yield from visit(child, (*scope, name), header)
    elif kind in {"ClassTemplateDecl", "FunctionTemplateDecl"}:
        # Skip implicit instantiations of the same declaration.
        for child in children:
            if child["kind"] == "CXXRecordDecl" or child["kind"] in METHODS:
                yield from visit(child, scope, header)
                break
    elif kind in RECORDS:
        public = node.get("tagUsed") == "struct"
        for child in children:
            if child["kind"] == "AccessSpecDecl":
                public = child["access"] == "public"
            elif public or child.get("name") == "cursor":
                yield from visit(child, (*scope, name), header)
    elif kind == "FriendDecl":
        for child in children:
            if child.get("name", "").startswith("operator"):
                yield from visit(child, scope, header)
    elif kind in METHODS or (kind == "FunctionDecl" and name.startswith("operator")):
        path = header.split("/webcpp/")[-1]
        if not path.startswith("intrusive/"):
            return
        line = loc.get("line")
        if not line:
            source = (ROOT / "source/include/webcpp" / path).read_bytes()
            line = source[:loc["offset"]].count(b"\n") + 1
        mode = "body"
        if node.get("explicitlyDeleted"):
            mode = "deleted"
        elif "explicitlyDefaulted" in node:
            mode = "defaulted"
        elif node.get("immediate"):
            mode = "consteval"
        yield (path, line, "::".join(scope[1:]), name, node["type"]["qualType"], mode)


# Clang emits the written base of a dependent class even before instantiation.
# Require the exact inventory, including nested and privately declared cursors.
CURSOR_BASES = {
    "detail::tree_iterator": "boost::iterator_facade",
    "detail::peak_iterator": "boost::iterator_facade",
    "linked_tree_impl::cursor": "boost::iterator_facade",
    "detail::vertex_cursor": "boost::stl_interfaces::v1::iterator_interface",
    "detail::edge_cursor": "boost::iterator_adaptor",
    "detail::binary_edges": "boost::iterator_facade",
    "radix_binding::cursor": "boost::iterator_facade",
    "radix_binding::ancestor_iterator": "boost::iterator_facade",
    "detail::bucket_dictionary::const_iterator": "boost::iterator_facade",
    "detail::succinct_cursor": "boost::stl_interfaces::v1::iterator_interface",
}


def iterator_bases(node, scope=()):
    """QLT-007. Check class definitions, ignoring comments and inclusion alone."""
    kind = node["kind"]
    if node.get("isImplicit") or kind == "ClassTemplateSpecializationDecl":
        return
    name = node.get("name", "")
    if kind in RECORDS and node.get("completeDefinition"):
        key = "::".join((*scope[1:], name))
        bases = set()
        for base in node.get("bases", []):
            for spelling in base["type"].values():
                if isinstance(spelling, str):
                    bases.add(spelling.partition("<")[0])
        operators = {entry.get("name") for entry in node.get("inner", [])}
        if (key in CURSOR_BASES or bases.intersection(CURSOR_BASES.values())
                or operators.intersection({"operator++", "operator--", "iterator_category",
                                           "iterator_concept"})):
            require(key in CURSOR_BASES, f"Review new iterator {key}")
            required = CURSOR_BASES[key]
            require(required in bases, f"{key} must use {required}")
            yield key
    if kind in RECORDS or kind == "NamespaceDecl":
        scope = (*scope, name)
    if kind in RECORDS or kind in {"NamespaceDecl", "ClassTemplateDecl"}:
        for child in node.get("inner", []):
            yield from iterator_bases(child, scope)


def iterator_control():
    fake = dict(kind="CXXRecordDecl", name="tree_iterator", completeDefinition=True,
                inner=[{"name": "operator++", "kind": "CXXMethodDecl"}])
    try:
        list(iterator_bases(fake, ("intrusive", "detail")))
    except ValueError as error:
        require("must use boost::iterator_facade" in str(error), "Wrong rejection")
    else:
        raise ValueError("Accepted a standalone iterator")


def declarations():
    args = ["clang++", "--target=x86_64-linux-gnu", "--sysroot=/", "--gcc-toolchain=/usr",
            "-std=c++23", "-Isource/include", "-I" + os.environ["WEBROOT"] + "/libs/config/include",
            "-isystem", os.environ["BOOST_INCLUDE"], "-fsyntax-only", "-Xclang",
            "-ast-dump=json", "-Xclang", "-ast-dump-filter=webcpp::intrusive", "-xc++", "-"]
    stream = subprocess.check_output(args, cwd=ROOT, input="#include <webcpp/intrusive.hpp>\n",
                                     text=True)
    iterator_control()
    cursors = set()
    found = set()
    for document in re.split(r'\n(?=\{\n  "id")', stream):
        tree = json.loads(document)
        found.update(visit(tree))
        cursors.update(iterator_bases(tree))
    require(cursors == CURSOR_BASES.keys(), f"Missing cursors {CURSOR_BASES.keys() - cursors}")
    print(len(cursors), "Boost iterator definitions, standalone replacement rejected")
    require(found and len({row[:2] for row in found}) == len(found),
            "Missing or ambiguous declaration location")
    return sorted(found)


def executions(directory):
    """Use unit and supplementary tests for execution evidence, never examples or benchmarks."""
    reports = defaultdict(set)
    for unit in sorted(coverage.inputs()):
        paths = sorted(directory.glob(unit + "_[0-9]*.gcov.json.gz"))
        require(paths, f"No profile for {unit}")
        for path in paths:
            with gzip.open(path) as stream:
                files = json.load(stream)["files"]
            for file in files:
                header = file["file"].split("/webcpp/")[-1]
                if not header.startswith("intrusive/"):
                    continue
                for fn in file["functions"]:
                    if fn["execution_count"]:
                        reports[header, fn["start_line"]].add(unit)
    return reports


# A defaulted constructor may generate no separate gcov body. Its use must
# still be visible in an actual construction or a concept tested by a driver.
DEFAULTS = {
    "detail::peak_iterator": "frontier_container",
    "detail::vertex_cursor": "graph",
    "detail::edge_cursor": "graph",
    "linked_graph": "graph",
    "detail::binary_edges": "graph",
    "linked_tree_impl::cursor": "linked",
    "radix_binding::cursor": "radix_tree",
    "snapshot_pool::id_type": "snapshot",
    "detail::tree_iterator": "dense",
}


def validate_anchors(files):
    """Guard the call sites as well as the expressions inside dependent checks."""
    markers = {
        "individual_traits": (
            "temporary_access<Tree>() && temporary_access<Tree const>()",
            "borrowed_links<base_tree>() && borrowed_links<member_tree>()",
            "unique_owner<Tree> && borrowed_records<Tree>()", "borrowed_keys<Tree>()",
            "borrowed_peaks<stream>()", "borrowed_records<wi::forest_stump<unsigned>>()",
            "unique_owner<wi::graph_edge>", "unique_owner<wi::graph_vertex>",
            "unique_owner<wi::linked_graph>", "unique_owner<wi::snapshot_pool<unsigned>>",
            "unique_owner<wi::depth_first_cursor<unsigned>>", "unique_owner<wi::sparse_aos<unsigned>>",
            "unique_owner<Tree> && unique_owner<buffer>", "sequence_contract<Tree>",
        ),
        "graph_test": ("vertex cursor{}", "index graph;", "shape_edge{} == shape_edge{}",
                       "Iter current{}", "std::declval<vertex>()[0]"),
        "linked_test": ("iter position{}", "position == iter{}"),
        "snapshot_test": ("pool::id_type const missing{}",),
        "frontier_container": ("check_iterator_laws(f)",),
        "radix_tree": ("check_iterator_laws(index)",),
        "dense_test": ("check_iterator_laws(view)",),
        "succinct": ("make_static_trie<methods>", "static_assert(method_view.node_count()"),
        "error_test": ("error_code.category().name()",),
    }
    for file, checks in markers.items():
        for marker in checks:
            require(marker in files[file], f"Missing {marker} in {file}")
    require(files["individual_traits"].count("describe<") == 13, "Review the binding matrix")


def negative_target(row):
    """Require a concrete expression for each deleted operation in addition to compiling it."""
    _, _, owner, member, _, _ = row
    if owner == "binary_graph_view":
        target, token = "graph", "!std::constructible_from<shape_view, wi::perfect_tree&&>"
    elif owner == "static_trie":
        target, token = "succinct", "!dangling_image<decltype(method_image)>"
    else:
        target = "individual_traits"
        if member == "operator=":
            token = "!std::is_copy_assignable_v<T>"
        elif member.split("<")[0] == owner.split("::")[-1]:
            token = "!std::is_copy_constructible_v<T>"
        elif member == "access":
            token = "access::access(std::declval<Tree&&>())"
        else:
            token = f".{member}("
    source = ROOT / "source/test" / ("individual_traits.cpp" if target == "individual_traits"
                                     else "graph_test.cpp" if target == "graph" else "succinct.cpp")
    text = code(source.read_text())
    if target == "individual_traits":
        text = text[text.index("concept unique_owner"):text.index("namespace descriptions")]
    require(token in text, f"Missing negative check for {owner}::{member}")
    return target


def evidence(row, hits):
    header, line, owner, member, _, kind = row
    if kind == "deleted":
        return "negative", negative_target(row)
    if hits.get((header, line)):
        return "executed", " ".join(sorted(hits[header, line]))
    if kind == "defaulted" and owner in DEFAULTS and member.split("<")[0] == owner.split("::")[-1]:
        return "construction", DEFAULTS[owner]
    if kind == "consteval" and owner == "static_trie":
        return "constant", "succinct"
    if owner == "detail::structural_category" and member == "structural_category":
        return "constant", "error"
    return "missing", ""


def rows_for(declared, hits):
    return [(*row, *evidence(row, hits)) for row in declared]


def check(rows):
    missing = [f"{r[0]}:{r[1]} {r[2]}::{r[3]}" for r in rows if not r[-1]]
    require(not missing, f"Missing members {missing}")
    require(any(row[-2] == "executed" for row in rows), "No runtime cases")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--write", type=Path, help="Write a candidate inventory for review")
    args = parser.parse_args()
    expected = coverage.manifest(coverage.inputs() | coverage.examples())
    require((args.directory / "inputs.sha256").read_text() == expected, "Stale coverage inputs")
    files = {p.stem: code(p.read_text()) for p in (ROOT / "source/test").glob("*.cpp")}
    validate_anchors(files)
    removed = files["individual_traits"].replace("borrowed_links<base_tree>()", "true")
    try:
        validate_anchors({**files, "individual_traits": removed})
    except ValueError as error:
        require("borrowed_links" in str(error), "Wrong negative test reason")
    else:
        raise ValueError("Uninstantiated test template accepted")
    declared = declarations()
    hits = executions(args.directory)
    rows = rows_for(declared, hits)
    report = StringIO()
    writer = csv.writer(report, lineterminator="\n")
    writer.writerow(("header", "line", "owner", "member", "signature", "definition",
                     "evidence", "test_targets"))
    writer.writerows(rows)
    check(rows)
    if args.write:
        args.write.write_text(report.getvalue())
    else:
        require(OUTPUT.read_text() == report.getvalue(), "Review changed overloads or test evidence")
    # Missing calls and extra overloads must fail independently.
    location = next(row[:2] for row in rows if row[-2] == "executed" and row[5] == "body")
    without = dict(hits)
    del without[location]
    extra = ("intrusive/new.hpp", 1, "extra", "read", "int ()", "body")
    for changed in (rows_for(declared, without), rows_for([*declared, extra], hits)):
        try:
            check(changed)
        except ValueError:
            continue
        raise ValueError("Missing test accepted")
    print(len(rows), "declarations including hidden friend operators")
    for mode in sorted({row[-2] for row in rows}):
        print(mode, sum(r[-2] == mode for r in rows))
    print("Rejected a missing instantiation, missing execution and a new untested member")


if __name__ == "__main__":
    main()
