# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Audit navigation from the beginner guide to the rendered MrDocs contracts."""

import argparse
from collections import Counter, defaultdict
from html.parser import HTMLParser
from pathlib import Path
import re


class Guide(HTMLParser):
    def __init__(self):
        super().__init__()
        self.ids = Counter()
        self.links = defaultdict(list)
        self.section = ""
        self.pending = ""
        self.headings = {}

    def handle_starttag(self, tag, attributes):
        attrs = dict(attributes)
        key = attrs.get("id", "")
        if key:
            self.ids[key] += 1
        if tag in ("h2", "h3", "h4"):
            self.pending = key
            self.headings[key] = ""
            if tag == "h2":
                self.section = key
        if tag == "a" and "href" in attrs:
            self.links[self.section].append(attrs["href"])

    def handle_data(self, text):
        if self.pending:
            self.headings[self.pending] += text

    def handle_endtag(self, tag):
        if tag in ("h2", "h3", "h4"):
            self.pending = ""


def require(condition, explanation):
    if not condition:
        raise ValueError(explanation)


def check(ref, rendered):
    guide = Guide()
    guide.feed(rendered)
    guide.close()
    duplicates = [key for key, count in guide.ids.items() if count != 1]
    require(not duplicates, f"Duplicate ids: {duplicates}")
    links = [url[1:] for values in guide.links.values() for url in values if url.startswith("#")]
    missing = set(links) - guide.ids.keys()
    require(not missing, f"Missing link targets: {missing}")
    headings = ("intrusive-introduction", "intrusive-containers", "intrusive-concepts",
                "intrusive-operations", "intrusive-errors", "intrusive-member-guide",
                "intrusive-reading", "intrusive-trees", "intrusive-tree-comparison",
                "intrusive-prefix", "intrusive-compressed-paths", "intrusive-buckets",
                "intrusive-succinct", "reference")
    for section in headings:
        require(guide.headings.get(section) and ("#" + section) in guide.links[""],
                f"Missing chapter or contents link: {section}")
    blocks = dict(re.findall(r"^\[#(webcpp-intrusive[\w-]*)\]\n(.*?)(?=^\[#|\Z)", ref, re.M | re.S))
    require(blocks and not (blocks.keys() - guide.ids.keys()), "Missing MrDocs declarations")
    concepts = set()
    for listing in ref.split("\n=== Concepts\n")[1:]:
        concepts.update(re.findall(r"link:#(webcpp-intrusive-[\w-]+)\[",
                                   listing.split("\n|===", 2)[1]))
    tree_concepts = {"webcpp-intrusive-trees-" + name for name in (
        "readable", "traversable", "appendable", "materialized", "keyed", "updatable", "single_root",
        "key_readable", "key_findable", "key_insertable", "key_erasable", "prefix_searchable",
        "longest_prefix_searchable", "prefix_enumerable")}
    require(tree_concepts <= concepts, "Missing tree contracts in generated reference")
    tables = {}
    for section in ("intrusive-containers", "intrusive-concepts", "intrusive-operations"):
        targets = {url[1:] for url in guide.links[section] if url.startswith("#webcpp-intrusive-")}
        require(targets and targets <= blocks.keys(), f"Invalid references in {section}")
        tables[section] = targets
    require(concepts and concepts <= tables["intrusive-concepts"],
            f"Missing concepts: {concepts - tables['intrusive-concepts']}")
    catalog = tables["intrusive-containers"] - {"webcpp-intrusive-merkle"}
    types = {"webcpp-intrusive-" + name for name in (
        "frontier", "basic_frontier", "dense_view", "dense_tree", "sparse_tree", "sparse_aos",
        "sparse_soa", "radix_index", "linked_tree", "linked_graph", "binary_graph_view",
        "depth_first_cursor", "snapshot_pool", "mmr", "hash_cache", "forest_stump", "perfect_tree",
        "merkle-proof_view", "multiproof_view", "forest_witness", "tree_traits",
        "basic_tree", "make_tree-0b", "basic_incremental_tree", "basic_dense_tree",
        "basic_mmr", "basic_sparse_tree", "node_layout", "storage", "dense_aos", "dense_soa")}
    require(types <= catalog, f"Missing selection rows: {types - catalog}")
    for name in concepts | catalog:
        block = blocks[name]
        require("\n=== Description\n" in block and "\n=== Synopsis\n" in block,
                f"Missing contract for {name}")
    operations = {key for key in guide.links["intrusive-trees"] if "-traits-" in key or "_traits-" in key}
    for name in ("topology", "layout", "storage", "materialization", "growth", "traversal",
                 "reduction"):
        prefix = "#webcpp-intrusive-trees-" + name + "_traits-"
        require(any(key.startswith(prefix) and "=== Specializations" in blocks[key[1:]]
                    for key in operations), f"Missing operational trait {name}")
    for topic in ("choice", "columns", "key", "methods", "questions"):
        require("intrusive-tree-" + topic in guide.ids, f"Missing worked section {topic}")
    print("Operational traits linked to their specialization tables", len(operations))
    reading = {url for url in guide.links["intrusive-reading"] if url.startswith("https://")}
    require(any("en.wikipedia.org/wiki/" in url for url in reading) and
            any("opendatastructures.org/" in url for url in reading) and
            any("doi.org/" in url for url in reading), "Missing reading links")
    print("Guide chapters in contents", len(headings), "required entries checked")
    print("All generated concepts linked with descriptions", len(concepts))
    print("Catalog declarations linked with descriptions", len(catalog))
    print("Algorithm table targets including overload groups", len(tables["intrusive-operations"]))
    for title in ("Synopsis", "Description", "Preconditions", "Postconditions"):
        count = len(re.findall("^=== " + title + "$", ref, re.M))
        require(count and count == sum(s == title for s in guide.headings.values()),
                f"Rendering discrepancy for {title}")
        print("Rendered", title, count)
    print("Reading section", len(reading), "external references, targets not fetched by this test")
    print("Local links", len(links), "missing", len(missing), "duplicate ids", len(duplicates))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path, help="B2-generated reference.adoc")
    parser.add_argument("guide", type=Path, help="B2-generated index.html")
    args = parser.parse_args()
    check(args.reference.read_text(encoding="utf-8"), args.guide.read_text(encoding="utf-8"))
