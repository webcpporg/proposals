# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Check the real Data Formats and Wire trees without generating an installation."""

import argparse
import re
import subprocess
import sys
from pathlib import Path

LIBRARIES = Path(__file__).resolve().parents[6] / "libraries"
SOURCE = Path("openspec/changes/genesis/reference/source")
FAMILY = LIBRARIES / "data_formats" / SOURCE
WIRE = LIBRARIES / "wire" / SOURCE
FORMATS = ("bencode", "cbor", "message_pack", "bson", "ubjson", "csv")
PREFIX = "webcpp/data_formats/"
NAMES = "|".join(FORMATS)
OLD_PATH = re.compile(rf"webcpp/(?:{NAMES}|data_format)(?:/|\.hpp)")
OLD_OWNER = re.compile(rf"\bwebcpp::(?:{NAMES}|data_format)\b")
ALIAS = re.compile(rf"\bnamespace\s+(?:{NAMES}|data_formats?)\s*=")
VERBS = r"serialize|parse_into|encode|decode|decode_into"
LOCAL_VERB = re.compile(rf"(?<!::)\b({VERBS})\s*\(|\busing\s+[\w:]+::({VERBS})\s*;")
INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', re.MULTILINE)


def reachable(graph, start):
    """Return all transitive dependencies, including external leaves."""
    reached = set()
    pending = [start]
    while pending:
        item = pending.pop()
        if item not in reached:
            reached.add(item)
            pending.extend(graph.get(item, ()))
    return reached


def targets(source):
    """Read the reference's B2 aliases, including local source and usage dependencies."""
    jam = re.sub(r"#[^\n]*", "", (source / "build.jam").read_text(encoding="utf-8"))
    graph = {}
    for name, body in re.findall(r"\balias\s+(\w+)\s*:(.*?);", jam, re.DOTALL):
        deps = body.split(":", 1)[0].split() + re.findall(r"<library>(\S+)", body)
        graph[name] = [dep.removeprefix("/webcpp/data_formats//") for dep in deps]
    return graph


def check_targets(family, wire):
    graph = targets(family)
    if "data_formats" not in graph:
        yield "missing data_formats target"
    wire_targets = targets(wire)
    if "wire" not in wire_targets or any(
            dep.startswith("/webcpp/") and not dep.startswith("/webcpp/config//")
            for dep in reachable(wire_targets, "wire")):
        yield "the Wire target must be independent"
    for name in ("data_formats", *FORMATS):
        deps = reachable(graph, name)
        if name not in graph or "data_formats" not in deps:
            yield f"{name} needs its own target and the family configuration"
        for dep in deps - {name, "data_formats"}:
            if dep in FORMATS or dep.endswith("_codecs") or dep.startswith("/webcpp/codecs/"):
                yield f"{name} reaches {dep}"
            if dep.startswith(tuple(f"/webcpp/{old}/" for old in FORMATS)):
                yield f"{name} reaches legacy target {dep}"
            if name in ("data_formats", "cbor") and dep.startswith(
                    ("/webcpp/wire/", "/webcpp/document/", "/webcpp//boost_json")):
                yield f"{name} reaches optional target {dep}"
    for name in FORMATS:
        deps = reachable(graph, name + "_codecs")
        if not {name, "/webcpp/codecs//codecs"} <= deps:
            yield f"{name} needs a separate Codecs adapter target"
    if not {"cbor", "/webcpp/wire//wire"} <= reachable(graph, "cbor_wire"):
        yield "missing optional cbor_wire target"


def source_headers(source):
    root = source / "include"
    for path in sorted(root.rglob("*.hpp")):
        text = path.read_text(encoding="utf-8")
        yield path.relative_to(root).as_posix(), re.sub(r"//[^\n]*|/\*.*?\*/", "", text,
                                                        flags=re.DOTALL)


def check_headers(family, wire):
    files = dict(source_headers(family))
    graph = {path: INCLUDE.findall(text) for path, text in files.items()}
    if graph.get("webcpp/data_formats.hpp") != [PREFIX + "config.hpp"]:
        yield "the family header must include only its configuration"
    if graph.get(PREFIX + "config.hpp") != ["webcpp/config.hpp"]:
        yield "the family configuration must depend only on Config"

    for path, text in source_headers(wire):
        if re.search(r"\bwebcpp(?:::|/)(?:data_formats|codecs)\b", text) or OLD_OWNER.search(text):
            yield f"{path}: Wire depends on a format or Codecs"
        if any(OLD_PATH.match(dep) for dep in INCLUDE.findall(text)):
            yield f"{path}: Wire includes a legacy format"
    if not (wire / "include/webcpp/wire.hpp").is_file():
        yield "missing Wire entry header"

    for path, text in files.items():
        if path != "webcpp/data_formats.hpp" and not path.startswith(PREFIX):
            yield f"{path}: header outside the family"
        if OLD_OWNER.search(text) or ALIAS.search(text):
            yield f"{path}: legacy owner or namespace alias"
        owner = path.removeprefix(PREFIX).split("/")[0].removesuffix(".hpp")
        for dep in graph[path]:
            if OLD_PATH.match(dep):
                yield f"{path}: legacy include {dep}"
            if dep.startswith(PREFIX) and dep not in files:
                yield f"{path}: missing {dep}"
            if dep.startswith(PREFIX):
                entry = dep.removeprefix(PREFIX).split("/")[0].removesuffix(".hpp")
                if entry in FORMATS and entry != owner:
                    yield f"{path}: includes sibling {entry}"
        # Codecs customization members and recognizer internals are not public format verbs.
        if "/detail/" not in path:
            public = re.sub(r"namespace webcpp::codecs\s*\{.*?^\}[ \t]*$", "", text,
                            flags=re.MULTILINE | re.DOTALL)
            for match in LOCAL_VERB.finditer(public):
                yield f"{path}: redundant operation {match[1] or match[2]}"

    for name in FORMATS:
        root = PREFIX + name
        headers = reachable(graph, root + ".hpp")
        error = root + "/error.hpp"
        declaration = f"namespace webcpp::data_formats::{name} {{"
        if error not in headers or declaration not in files.get(error, ""):
            yield f"{name}: native entry must expose its own error namespace"
        forbidden = ("webcpp/codecs", "webcpp/document", "boost/json")
        if name == "cbor":
            forbidden += ("webcpp/wire",)
        for dep in headers:
            if dep.startswith(forbidden):
                yield f"{name}: native entry reaches {dep}"
        adapter = root + ("/adapters/wire/codecs.hpp" if name == "cbor" else "/codecs.hpp")
        text = files.get(adapter, "")
        if "namespace webcpp::codecs" not in text or "struct value_codec" not in text:
            yield f"{adapter}: missing Codecs customization"
        for verb in ("encode", "decode", "decode_into"):
            if not re.search(rf"\bstatic\s+[^;{{}}]*\b{verb}\s*\(", text):
                yield f"{adapter}: missing {verb} hook"


def check_contracts(family, wire):
    """Require exactly one independent fixture and the shared tests for every component."""
    test = family / "test"
    registry = test / "support/formats.hpp"
    if not registry.is_file():
        yield "missing shared fixture registry"
        return
    declared = {name.removesuffix("_codecs") for name in targets(family)
                if name.endswith("_codecs")}
    headers = {path.stem for path in (family / "include/webcpp/data_formats").glob("*.hpp")
               if path.stem != "config"}
    required = declared | headers | set(FORMATS)
    for label, names in (("format inventory", set(FORMATS)), ("component headers", headers),
                         ("Codecs adapters", declared)):
        if names != required:
            yield f"{label} missing {sorted(required - names)}"
    text = registry.read_text(encoding="utf-8")
    specs = re.findall(r"visit\(contract<df::(\w+)::[\w:]+,\s*root_kind::(\w+)>\s*\{(.*?)\}\);",
                       text, re.DOTALL)
    registered = [name for name, _, _ in specs]
    if sorted(registered) != sorted(required):
        yield f"shared fixture coverage mismatch: {sorted(registered)} expected {sorted(required)}"
    for name, root, body in specs:
        if f'.name = "{name}"' not in body:
            yield f"{name}: fixture identity mismatch"
        for member in ("bytes", "invalid"):
            if not re.search(rf'\.{member}\s*=\s*"[^"]+', body):
                yield f"{name}: missing literal {member} fixture"
        excluded = re.search(r'\.nested_exclusion\s*=\s*"[^"]+', body) is not None
        if root not in ("value", "document", "table") or excluded != (root == "table"):
            yield f"{name}: unsupported root or missing exclusion reason"

    jam = (test / "Jamfile").read_text(encoding="utf-8")
    for suite in ("family_contracts", "reuse"):
        source = test / f"{suite}.cpp"
        if not source.is_file() or "formats::each(" not in source.read_text(encoding="utf-8"):
            yield f"{suite}: must run every registered format"
        if not re.search(rf"webcpp\.run\s+{suite}\s*:\s*{suite}\.cpp\s*:\s*\$\(contract-libraries\)", jam):
            yield f"{suite}: missing shared test registration"
    integration = wire / "test/conformance"
    build = (integration / "Jamfile").read_text(encoding="utf-8")
    for name in sorted(required):
        if f"//{name}_codecs" not in jam:
            yield f"{name}: missing test dependency"
        if not re.search(rf"webcpp\.run\s+{name}\s*:\s*{name}\.cpp", build):
            yield f"{name}: missing specialized conformance program"
        source = integration / f"{name}.cpp"
        content = source.read_text(encoding="utf-8") if source.is_file() else ""
        for operation in ("exact_bytes", "typed_recovery", "events_and_views", "pull_serializer",
                          "ordering", "closed_records_and_overflow"):
            if not re.search(rf"^\s*{operation}\(\);", content, re.MULTILINE):
                yield f"{name}: missing specialized contract {operation}"


def check(family, wire):
    """Collect actionable errors for the actual include and target graphs."""
    return sorted([*check_headers(family, wire), *check_targets(family, wire),
                   *check_contracts(family, wire)])


def compile_surface(compiler, family, wire, includes):
    """Ask a C++ compiler to reject aliases and any surviving public overload sets."""
    lines = ["#include <webcpp/data_formats.hpp>"]
    for name in FORMATS:
        adapter = "adapters/wire/codecs" if name == "cbor" else "codecs"
        lines.extend([f"#include <webcpp/data_formats/{name}.hpp>",
                      f"#include <webcpp/data_formats/{name}/{adapter}.hpp>"])
    # A namespace alias cannot be reopened. A variable cannot share its name
    # with an existing namespace or an overload set. These declarations stay
    # inside this syntax-only translation unit.
    for name in FORMATS:
        lines.append(f"namespace webcpp {{ inline constexpr int {name} = 0; }}")
        for suffix in ("", "::adapters"):
            lines.append(f"namespace webcpp::data_formats::{name}{suffix} {{")
            for verb in VERBS.split("|"):
                lines.append(f"inline constexpr int {verb} = 0;")
            lines.append("}")
    flags = [compiler, "-std=c++23", "-fsyntax-only", "-x", "c++"]
    for directory in (family / "include", wire / "include", *includes):
        flags.extend(["-I", str(directory)])
    for mode in ("-fexceptions", "-fno-exceptions"):
        result = subprocess.run([*flags, mode, "-"], input="\n".join(lines) + "\n", text=True)
        if result.returncode:
            yield f"public namespace check failed with {mode}"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=FAMILY)
    parser.add_argument("--wire", type=Path, default=WIRE)
    parser.add_argument("--compiler", help="also check C++ declarations with a Clang or GCC driver")
    parser.add_argument("--include", action="append", type=Path, default=[],
                        help="dependency include directory for the optional compiler check")
    args = parser.parse_args()
    problems = check(args.source, args.wire)
    if args.compiler:
        problems.extend(compile_surface(args.compiler, args.source, args.wire, args.include))
    for problem in problems:
        print(problem, file=sys.stderr)
    print(f"Checked {len(FORMATS)} data formats and Wire: {len(problems)} problems")
    return int(bool(problems))


if __name__ == "__main__":
    sys.exit(main())
