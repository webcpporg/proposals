# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Audit the two individual test maps offline. Run --self-test for omission checks.

Recognize the declaration and test conventions of these headers. The source
checks complement the compiled tests, which resolve overloads and types.
"""

import argparse
from collections import Counter
import csv
from functools import cache
from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[1]
INCLUDE = ROOT / "source/include/webcpp/intrusive"
TEST = ROOT / "source/test"


def require(condition, message):
    if not condition:
        raise ValueError(message)


@cache
def code(text):
    """Ignore comments and quoted text, keeping line numbers for links."""
    return re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'',
                  lambda m: "\n" * m[0].count("\n"), text, flags=re.S)


def compact(text):
    return re.sub(r"\s+|wi::|std::", "", text)


def inputs():
    paths = [*INCLUDE.rglob("*.hpp"), TEST / "individual_algorithms.cpp",
             TEST / "individual_traits.cpp", TEST / "Jamfile", TEST / "tree_test.cpp",
             TEST / "support/level_operations.hpp", ROOT / "individual-algorithms.md",
             ROOT / "individual-traits.md", ROOT / "algorithms.md",
             ROOT / "evidence/algorithm-inventory.csv"]
    return {path: path.read_text() for path in paths}


def same(actual, expected, label):
    left, right = Counter(actual), Counter(expected)
    require(left == right, f"{label} missing {right - left}, unexpected {left - right}")


def test_source(files, name):
    unit = f"individual_{name}"
    entry = rf"^intrusive-run\s+{unit}\s*:\s*{unit}\.cpp\s*;"
    require(re.search(entry, files[TEST / "Jamfile"], re.M), f"Unregistered {unit}")
    text = code(files[TEST / (unit + ".cpp")])
    require(text.count("int main()") == 1, f"Missing entry point in {unit}")
    return text


def headers(files):
    for path, text in files.items():
        if path.is_relative_to(INCLUDE):
            yield path.relative_to(INCLUDE).as_posix(), code(text)


def block_end(text, start):
    depth = 1
    for position in range(start, len(text)):
        depth += (text[position] == "{") - (text[position] == "}")
        if not depth:
            return position
    raise ValueError("Unclosed C++ block")


@cache
def public_functions(source):
    """Read namespace functions, excluding nested helper namespaces and members."""
    declaration = re.compile(
        r"^(?:template\s*<[^;{}]+>[ \t]+)?"
        r"(?:\[\[nodiscard\]\]\s*)?(?:(?:inline|constexpr|consteval|static|const)\s+)*"
        r"(?:decltype\(auto\)|[\w:<>]+)(?:\s+const)?[&*]?[ \t]+(\w+)\s*\(((?:[^;{}]|\{\})*?\))"
        r"(?:\s+noexcept)?(?:\s*->[^;{]*)?\s*(?=\{|;|=\s*delete)", re.M)
    # The project formats namespace-level declarations in column zero.
    while found := re.search(r"^namespace detail \{", source, re.M):
        source = source[:found.start()] + source[block_end(source, found.end()) + 1:]
    return [(match[1], match[2]) for match in declaration.finditer(source)
            if not source.startswith("= delete", match.end())]


def operations(files):
    for header, source in headers(files):
        for name, params in public_functions(source):
            yield header, name, params


def direct_forms(name, params):
    if name in ("append", "append_range", "compute_root", "root"):
        mode = "external" if "Parent" in params else "bound"
        if "node_history" in params:
            mode = "history"
        kind = "_iterators" if "Input input_first" in params else "_range"
        return "_" + mode + (kind if name in ("append_range", "compute_root") else "")
    if name == "append_forest_range":
        return "_iterators" if "Input input_first" in params else "_range"
    if name in ("consistency_size", "make_consistency_proof", "verify_consistency"):
        return "_interval" if "log_interval" in params else "_prefix"
    if name == "diff" and "dense_view" in params:
        return "_dense"
    if name == "as_graph":
        return "_perfect" if "perfect_tree" in params else "_linked"
    if name == "required_levels" and "Count" in params:
        return "_wide"
    return ""


def algorithms(files):
    unit = test_source(files, "algorithms")
    doc = files[ROOT / "individual-algorithms.md"]
    declarations = list(operations(files))
    public = [(header, name) for header, name, _ in declarations if header.startswith("algorithm/")]
    inventory = list(csv.DictReader(files[ROOT / "evidence/algorithm-inventory.csv"].splitlines()))
    same(((row["header"], row["name"], int(row["declarations"])) for row in inventory),
         ((*key, count) for key, count in Counter(public).items()), "Family inventory")
    table = re.findall(r"^\| (\w+\.hpp) \| ([\w, ]+) \|", files[ROOT / "algorithms.md"], re.M)
    same((("algorithm/" + header, name) for header, cell in table for name in cell.split(", ")),
         set(public), "Family table")
    same((p.name for p in files if p.parent == INCLUDE / "algorithm"),
         (header for header, _ in table), "Algorithm headers")

    counts = f"{len(set(public))} public algorithm names and {len(public)} declarations"
    require(counts in " ".join(files[ROOT / "algorithms.md"].split()), "Stale design totals")
    summary = f"{len(set(public))} names and {len(public)} declarations across {len(table)} headers"
    require(summary in " ".join(doc.split()), "Stale individual totals")
    expected = [(Path(h).name, n, "test_" + n + direct_forms(n, p)) for h, n, p in declarations]
    rows = re.findall(r"^\| `(\w+\.hpp)` \| `(\w+)` \| [^|]+ \| \[`(test_\w+)`\]", doc, re.M)
    same(rows, expected, "Algorithm mappings")
    cases = {m[1]: m for m in re.finditer(r"^void (test_\w+)\(\) \{(.*?)^\}", unit, re.S | re.M)}
    same(cases.keys(), [case for _, _, case in rows] + ["test_linked_graph_adl"], "Named cases")
    main = unit.split("int main()", 1)[-1]
    same(re.findall(r"\b(test_\w+)\(\);", main), cases.keys(), "Called cases")
    links = re.findall(r"\[`(test_\w+)`\]\(source/test/individual_algorithms.cpp#L(\d+)\)", doc)
    same(links, ((name, str(1 + unit.count("\n", 0, m.start()))) for name, m in cases.items()),
         "Named case links")
    for _, name, case in rows:
        body = cases[case][2]
        call = re.search(rf"\bwi::{name}(?:<[^;()]+>)?\s*\(", body)
        require(call and re.search(r"\b(?:BOOST_TEST\w*|static_assert|check_records)\(", body),
                f"Missing direct assertion in {case}")
        if case.endswith(("_iterators", "_range")) and name != "assign_range":
            first_call = body[call.end():].split(";", 1)[0]
            require((".begin()" in first_call) == case.endswith("_iterators"),
                    f"Wrong input in {case}")
        if case.endswith(("_bound", "_external")) or name in ("append_range", "compute_root"):
            marker = "external" if "_external" in case else "configured"
            if "_history" in case:
                marker = "history"
            require(re.search(rf"\b{marker}\b", body), f"Wrong state in {case}")
        if name == "diff":
            require(("<unsigned>" in call[0]) == case.endswith("_dense"), f"Wrong view in {case}")
        if name in ("make_consistency_proof", "verify_consistency", "consistency_size"):
            require(("suffix" in body) == case.endswith("_interval"), f"Wrong interval in {case}")
        if name == "required_levels":
            require(("<std::uint64_t>" in call[0]) == case.endswith("_wide"),
                    f"Wrong counter in {case}")
    for adapter in ("perfect", "linked"):
        body = cases[f"test_as_graph_{adapter}"][2]
        require(f"wi::{adapter}_tree" in body and "static_assert(!accepts_temporary<" in body,
                f"Wrong {adapter} graph adapter")
    for case in ("test_linked_graph_adl", "test_as_graph_perfect", "test_as_graph_linked"):
        friends = {"out_edges", "out_degree", "source", "target"}
        if case.endswith("_adl"):
            friends.update({"num_vertices", "vertices", "in_edges", "in_degree", "degree"})
        for name in friends:
            require(re.search(rf"\b{name}\(", cases[case][2]), f"Missing {name} in {case}")
    graph = code(files[INCLUDE / "graph.hpp"])
    same(re.findall(r"friend (?:auto|\w+) (\w+)\(", graph),
         ["vertices", "num_vertices", "in_edges", "in_degree", "degree"] +
         ["out_edges", "out_degree", "source", "target"] * 2, "Graph customization functions")
    return len(set(public)), len(public), len(declarations) - len(public), len(cases)


ARENAS = {
    "sparse.hpp": "Sparse arena",
    "compressed_sparse.hpp": "Compressed sparse arena",
    "bucket_tree.hpp": "bucket_arena",
}

# The constraints on storage_traits<T> select three unrelated families.
# The direct cases use concrete types and some local aliases.
INSTANTIATIONS = {
    "span<optional<T>>": ("slots",),
    "dense_aos<T>": ("dense_aos<unsigned>",),
    "dense_soa<T>": ("dense_soa<unsigned>",),
    "Sparse arena": ("sparse_aos<unsigned,uint8_t>", "sparse_soa<unsigned,uint16_t>"),
    "Compressed sparse arena": ("rows", "columns"),
    "radix_aos": ("radix_aos<unsigned,1>",),
    "radix_soa": ("radix_soa<unsigned,1>",),
    "bucket_arena": ("bucket_arena<unsigned>", "bucket_arena<unsigned,uint16_t,ordered_bucket>"),
}

MODELS = {"Frontier": "basic_frontier", "Dense": "dense_tree", "History": "mmr",
          "Sparse": "sparse_impl", "Compressed sparse": "compact_impl",
          "Radix": "radix_binding", "Bucket": "bucket_dictionary",
          "Succinct": "basic_succinct_trie_view"}


def specializations(files):
    pattern = re.compile(
        r"^(?:template\s*<[^;{}]*>\s+)?(?:struct|class) (\w+_traits)"
        r"\s*<([^;{]+)>\s*\{\s*(private:)?", re.M)
    for header, text in headers(files):
        for match in pattern.finditer(text):
            family, arguments, private = match.groups()
            if private and "public:" in text[match.end():block_end(text, match.end())]:
                private = False
            args = re.sub(r"\s+", " ", arguments.replace("std::", "")).strip()
            if family == "storage_traits":
                if args == "T":
                    require(header in ARENAS, f"Unknown arena in {header}")
                    args = ARENAS[header]
                elif args.startswith(("radix_aos<", "radix_soa<")):
                    args = args.split("<")[0]
            yield family, args, bool(private)


def direct_trait(family, args, private, references, scopes):
    names = re.findall(r"`([\w:]+)`", references)
    choices = [name.split("::")[0] for name in names if name.split("::")[0] in scopes]
    require(choices, f"Missing test scope for {family}<{args}>")
    scope = choices[0]
    text = compact(scopes[scope]).replace("trees::", "wt::")
    require(("descriptions::complete" in names) == private, f"Access mismatch for {family}<{args}>")
    forms = INSTANTIATIONS.get(args, (compact(args),))
    if args == "Order, lifted_layout":
        modes = ("terminal", "periodic") if private else ("compressed_commitments<>", "periodic")
        forms = [mode + ",lifted_layout" for mode in modes]
    for form in forms:
        needle = f"wt::{family}<{form}>"
        if private:
            require(f"static_assert(complete<{needle}>);" in text,
                    f"Missing type check for {needle}")
            continue
        aliases = re.findall(r"using(\w+)=" + re.escape(needle) + ";", text)
        require(needle + "::" in text or any(alias + "::" in text for alias in aliases),
                f"Missing direct use of {needle} in {scope}")


def traits(files):
    unit = test_source(files, "traits")
    doc = files[ROOT / "individual-traits.md"]
    tests = {}
    for match in re.finditer(r"^(?:namespace (\w+)|void (\w+)\(\)) \{", unit, re.M):
        tests[match[1] or match[2]] = unit[match.end():block_end(unit, match.end())]
    require('#include "support/level_operations.hpp"' in files[TEST / "tree_test.cpp"],
            "Missing level operations support")
    level = code(files[TEST / "support/level_operations.hpp"])
    tests.update(post_order=level, recorded=level)
    # Check that each runtime case is called, including the three dense variants.
    main = compact(unit.split("int main()", 1)[-1])
    for case in re.findall(r"^void (\w+)\(\) \{", unit, re.M):
        if case in {"dense_materialization", "dense_growth", "dense_reduction", "dense_traversal"}:
            require(case + "<Order>();" in compact(tests["dense_cases"]), f"Uncalled {case}")
        else:
            require(case + "(" in main or case + "<" in main, f"Uncalled {case}")
    for order in ("inorder_layout", "heap_layout", "void"):
        require(f"dense_cases<{order}>();" in main, f"Uncalled dense order {order}")
    definitions = list(specializations(files))
    private = {(family, args): restricted for family, args, restricted in definitions}
    rows = re.findall(r"^\| `(\w+_traits)` \| ([^|]+) \| ([^|]+) \|$", doc, re.M)
    rows = [(family, args.replace("`", "").removeprefix("Dense "), refs)
            for family, args, refs in rows]
    same(((family, args) for family, args, _ in rows),
         ((family, args) for family, args, _ in definitions), "Trait specialization map")
    for family, args, references in rows:
        direct_trait(family, args, private[family, args], references, tests)
    families = re.findall(r"^struct (\w+_traits);", files[INCLUDE / "trees/operations.hpp"], re.M)
    same(families, {name for name, _, _ in definitions}, "Operational families")
    same(re.findall(r"static_assert\(!complete<wt::(\w+_traits)<", unit),
         families, "Negative primary checks")
    models = [model for _, text in headers(files)
              for model in re.findall(r"^struct tree_model<(\w+)<", text, re.M)]
    same(models, MODELS.values(), "Tree models")
    table = doc.split("## Descriptive traits and options")[-1].split("## Operational traits")[0]
    examples = re.findall(r"^\| ([\w ]+) \| (`[^|]+) \|", table, re.M)
    same((name for name, _ in examples), MODELS.keys(), "Descriptive model rows")
    descriptions = compact(tests["descriptions"])
    for _, entries in examples:
        for model in re.findall(r"`([^`]+)`", entries):
            require(f"static_assert(describe<{compact(model)}," in descriptions,
                    f"Missing descriptive check for {model}")
    require(f"all {len(rows)} specializations" in doc, "Stale trait total")
    require(len(private) == len(rows), "Ambiguous trait names")
    require("wt::storage_traits<descriptions::hashed>" in tests["hash_storage"],
            "Missing hashed arena test")
    require(sum(private.values()) == 6, "Stale private trait count")
    for hook in ("base_tree", "member_tree"):
        require(f"hook_traits<{hook}>();" in main, f"Missing {hook}")
    require("is_error_code_enum<error>::value" in unit, "Missing error code enum test")
    require(tests["frontier_access"].count("wi::frontier_access<") == 2, "Missing frontier trait")
    require(tests["graph_traits"].count("boost::graph_traits<") == 3, "Missing graph trait")
    return len(families), len(rows), sum(private.values()), len(models)


def self_test(files):
    """Mutate one in-memory input at a time and verify the expected rejection."""
    alg = TEST / "individual_algorithms.cpp"
    trait = TEST / "individual_traits.cpp"
    cases = [
        (algorithms, INCLUDE / "algorithm/append.hpp", "namespace webcpp::intrusive {",
         "namespace webcpp::intrusive {\n[[nodiscard]] bool append(int);", "Family inventory"),
        (algorithms, INCLUDE / "algorithm/root.hpp", "namespace webcpp::intrusive {",
         "namespace webcpp::intrusive {\ninline bool extra(int);", "Family inventory"),
        (algorithms, ROOT / "evidence/algorithm-inventory.csv", ",append_range,6,",
         ",append_range,5,", "Family inventory"),
        (algorithms, ROOT / "individual-algorithms.md", "`test_append_external`",
         "`test_append_bound`", "Algorithm mappings"),
        (algorithms, alg, "wi::append_range(history,", "/*wi::append_range(history,*/ other(",
         "Missing direct assertion"),
        (algorithms, alg, "test_fold_hashes();", "", "Called cases"),
        (algorithms, alg, "static_assert(!accepts_temporary<wi::perfect_tree>);",
         "static_assert(true);", "Wrong perfect graph adapter"),
        (algorithms, alg, "wi::diff<unsigned>", "wi::diff", "Wrong view"),
        (algorithms, alg, "wi::append_range(history, leaves.begin(), leaves.begin() + 2,",
         "wi::append_range(history, leaves,", "Wrong input"),
        (algorithms, TEST / "Jamfile", "intrusive-run individual_algorithms",
         "# removed individual_algorithms", "Unregistered"),
        (traits, INCLUDE / "trees/operations.hpp", "struct topology_traits;",
         "struct topology_traits;\ntemplate <> struct topology_traits<extra> {};",
         "Trait specialization map"),
        (traits, ROOT / "individual-traits.md", "`binary_trie`", "`binary_topology`",
         "Trait specialization map"),
        (traits, trait, "wt::topology_traits<wi::byte_trie>",
         "wt::topology_traits<wi::binary_trie>", "Missing direct use"),
        (traits, trait, "complete<wt::layout_traits<wi::linked_layout>>", "true",
         "Missing type check"),
        (traits, TEST / "Jamfile", "intrusive-run individual_traits",
         "# removed individual_traits", "Unregistered"),
        (traits, trait, "dense_cases<void>();", "", "Uncalled dense order"),
        (traits, trait, "describe<wi::basic_mmr<unsigned>", "describe<other>",
         "Missing descriptive check"),
        (traits, TEST / "support/level_operations.hpp", "recorded::size(", "other::size(",
         "Missing direct use"),
    ]
    for audit, path, before, after, reason in cases:
        require(before in files[path], f"Obsolete negative test input {before}")
        changed = files[path].replace(before, after)
        try:
            audit({**files, path: changed})
        except ValueError as error:
            require(str(error).startswith(reason), f"{before} rejected for wrong reason {error}")
        else:
            raise ValueError(f"Undetected omission in {path.name} for {before}")
    print("Rejected drift examples", len(cases))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    files = inputs()
    names, declarations, other, cases = algorithms(files)
    print(names, "algorithm names,", declarations, "declarations,", other,
          "other namespace functions,", cases, "named cases")
    families, count, private, models = traits(files)
    print(families, "trait families,", count, "specializations,", private,
          "restricted to type checks,", models, "tree models")
    if args.self_test:
        self_test(files)


if __name__ == "__main__":
    main()
