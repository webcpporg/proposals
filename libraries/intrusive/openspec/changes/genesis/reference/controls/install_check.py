# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Build independent CUT-010 clients or check the recorded delivery offline."""

import argparse
import csv
import hashlib
import itertools
import platform
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys


REF = Path(__file__).resolve().parents[1]
SOURCE = REF / "source"
EXAMPLES = SOURCE / "example"
COMPILERS = ("gcc-14", "clang-24")
MODES = ("on", "off")
FLAGS = ["-std=c++23", "-O0", "-Wall", "-Wextra", "-Werror"]
KEY = ["compiler", "exceptions", "program"]
COLUMNS = {
    "manifest": ["path", "sha256"],
    "deps": KEY + ["paths"],
    "results": KEY + ["source_sha256", "expected_sha256", "output_sha256",
                      "binary_sha256", "dependencies_sha256", "status"],
}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(data):
    return hashlib.sha256(data).hexdigest()


# Record exactly which directory and external dependencies each client needs.
CLIENTS = {
    "bitcoin": "bitcoin", "bitcoin_frontier": "bitcoin", "taproot": "bitcoin",
    "external_frontier": "bitcoin", "bittorrent": "torrent", "mls": "mls",
    "linked_mls": "mls", "mssmt": "mssmt", "utreexo": "utreexo",
    "consistency": "ct", "merkle_profiles": "composition", "tree": "trees",
    "radix_quick": "radix",
    "ipv4": "radix",
    "ipv6": "radix",
    "prefix_search": "radix",
    "radix_aos": "radix",
    "radix_soa": "radix",
    "radix_wasm": "radix",
    "compact": "compact",
    "terminal": "compact", "checkpoints": "compact",
    "burst": "buckets",
    "hat": "buckets",
    "external": "buckets",
    "capacity": "buckets",
    "rank_select": "succinct",
    "louds": "succinct",
    "constexpr": "succinct",
    "static_dictionary": "succinct",
    "autocomplete": "succinct",
}


def selection(program):
    if program in ("linked_mls", "tree", "terminal", "checkpoints") or CLIENTS[program] in ("radix", "succinct", "buckets"):
        return ()
    if program == "compact":
        return ("mssmt",)
    if program == "merkle_profiles":
        return ("torrent", "ct", "utreexo")
    return (CLIENTS[program],)


def client_path(program, suffix="cpp"):
    return f"consumer/intrusive/examples/{CLIENTS[program]}/{program}.{suffix}"


def registrations(jamfile):
    names = {}
    text = re.sub(r"#[^\n]*", "", jamfile)
    for statement in text.split(";"):
        fields = statement.split()
        if not fields or fields[0] != "webcpp.example":
            continue
        require(len(fields) > 1, "empty registration")
        program = Path(fields[1]).stem
        require(program in CLIENTS and program not in names, "unknown or duplicate " + program)
        directories = selection(program)
        expected = [client_path(program).removeprefix("consumer/")]
        if directories:
            expected += [":", "<include>.", "<library>/webcpp/hash//hash"]
        require(fields[1:] == expected, "example requirements " + program)
        names[program] = directories
    return names


def check_targets(jamfile):
    text = re.sub(r"#[^\n]*", "", jamfile)
    statements = [part.split() for part in text.split(";") if part.strip()]
    require(statements == [["project", "/webcpp/intrusive"],
                           ["alias", "intrusive", ":", ":", ":", ":", "<include>include",
                            "<library>/boost//headers", "<library>/webcpp/config//config"]],
            "public target dependency drift")


def programs():
    check_targets((SOURCE / "build.jam").read_text())
    jamfile = (EXAMPLES / "Jamfile").read_text()
    projects = re.findall(r"^project\s*:\s*requirements\s*([^;]*);", jamfile, re.M)
    require([line.split() for line in projects] == [["<library>/webcpp/intrusive//intrusive"]],
            "unexpected default example dependencies")
    names = registrations(jamfile)
    require(names.keys() == CLIENTS.keys(), "example registrations")
    for suffix in ("cpp", "expected"):
        paths = {"consumer/" + p.relative_to(EXAMPLES).as_posix()
                 for p in EXAMPLES.rglob("*." + suffix)}
        require(paths == {client_path(p, suffix) for p in names}, "example inventory " + suffix)
    return sorted(names)


def include_flags(program=None):
    flags = ["-Iinclude"]
    if program and selection(program):
        flags += ["-Iproviders/include", f"-Iclients/{program}/consumer"]
    return flags


def example_headers(program):
    """Find the literal example includes needed by one client before compiling."""
    directories = set(selection(program))
    allowed = directories | {"support"} if directories else set()
    pending = [EXAMPLES / client_path(program).removeprefix("consumer/")]
    files = set()
    while pending:
        source = pending.pop()
        for delimiter, include in re.findall(r'^\s*#\s*include\s*([<"])([^">]+)',
                                              source.read_text(), re.M):
            if delimiter == '"':
                target = source.parent / include
            elif include.startswith("intrusive/examples/"):
                target = EXAMPLES / include
            else:
                continue
            target = target.resolve()
            path = target.relative_to(EXAMPLES.resolve())
            require(path.parts[:2] == ("intrusive", "examples") and len(path.parts) == 4 and
                    path.suffix == ".hpp" and path.parent.name in allowed,
                    "example dependency mismatch " + str(path))
            if source.suffix == ".hpp":
                require(path.parent.name in (source.parent.name, "support"),
                        "cross-example dependency " + str(path))
            name = "consumer/" + path.as_posix()
            if name not in files:
                files.add(name)
                pending.append(target)
    require({Path(name).parent.name for name in files} == allowed,
            "incomplete example dependency set " + program)
    return files


def stage_example(work, program, inputs):
    # A private root keeps other examples invisible even to relative includes.
    for name in example_headers(program) | {client_path(program)}:
        dest = work / "clients" / program / name
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(inputs[name], dest)


def check_paths(program, files):
    """Confirm the preflight include set against actual compiler output."""
    observed = {name for name in files if name.startswith("consumer/")}
    require(observed == example_headers(program) | {client_path(program)},
            "example dependency mismatch " + program)
    require(any(path.startswith("providers/") for path in files) == bool(selection(program)),
            "provider dependency mismatch " + program)


def visibility(manifest):
    headers = {name for name in manifest if name.startswith("consumer/") and name.endswith(".hpp")}
    required = set().union(*(example_headers(program) for program in CLIENTS))
    require(headers == required, "unused or missing example headers")
    # The core and the core plus Hash must both hide every example header.
    for program in [None, *sorted(CLIENTS)]:
        selected = example_headers(program) if program else set()
        flags = include_flags(program)
        if program is None:
            flags.append("-Iproviders/include")
        checks = []
        expected = {path.removeprefix("consumer/"): path in selected for path in headers}
        expected["webcpp/hash/digest.hpp"] = expected["webcpp/secure.hpp"] = len(flags) > 1
        for header, visible in sorted(expected.items()):
            checks.extend([f"#if __has_include(<{header}>) != {int(visible)}",
                           f'#error "unexpected visibility of {header}"', "#endif"])
        marker = f"visible={program or 'digest-only'} headers={len(selected)}"
        yield marker, flags, "\n".join(checks) + "\n"


# Stage precisely the public digest surface and its transitive dependencies.
DIGEST_HEADERS = {"backends/hash2.hpp", "byte_pieces.hpp", "config.hpp",
                  "detail/engines.hpp", "detail/limits.hpp", "digest.hpp",
                  "error.hpp", "hmac.hpp", "kdf.hpp"}


def excluded(path):
    path = path.removeprefix("providers/")
    base = "include/webcpp/hash/"
    return path == "include/webcpp/hash.hpp" or (
        path.startswith(base) and path.removeprefix(base) not in DIGEST_HEADERS)


def registered_headers(source):
    """Reconcile the public include tree with every headers-alone declaration."""
    base = source / "include/webcpp"
    jam = re.sub(r"#[^\n]*", "", (source / "test/Jamfile").read_text())
    rule = r"webcpp\.headers-alone\s+intrusive\s*:\s*\.\./include\s*:\s*([^:;]+);"
    groups = re.findall(rule, jam)
    require(groups and len(groups) == jam.count("webcpp.headers-alone"), "header rules")
    covered = set()
    for group in groups:
        for pattern in group.split():
            require(re.fullmatch(r"(?:\w+/)*(?:\w+|\*)\.hpp", pattern), pattern)
            matches = set(base.glob(pattern))
            require(matches and not covered.intersection(matches), "header coverage " + pattern)
            covered.update(matches)
    require(covered == set(base.rglob("*.hpp")), "incomplete headers-alone inventory")
    return covered


def inputs(webcpp):
    files = {"consumer/" + p.relative_to(EXAMPLES).as_posix(): p
             for p in EXAMPLES.rglob("*") if p.is_file()
             and (p.suffix in {".cpp", ".hpp", ".expected"} or p.name == "Jamfile")}
    roots = [SOURCE]
    if webcpp:
        roots.extend(webcpp / "libs" / lib for lib in ("config", "secure", "hash"))
        files["support/throw_exception.cpp"] = webcpp / "tools/throw_exception.cpp"
    for root in roots:
        headers = root / "include/webcpp"
        require(headers.is_dir(), "missing " + str(headers))
        for source in headers.rglob("*"):
            if source.is_file():
                path = source.relative_to(root).as_posix()
                if root != SOURCE and root.name in ("hash", "secure"):
                    path = "providers/" + path
                if not excluded(path):
                    require(path not in files, "prefix collision " + path)
                    files[path] = source
    core = {name for name in files if name.startswith("include/webcpp/intrusive")}
    require(core == {p.relative_to(SOURCE).as_posix() for p in registered_headers(SOURCE)},
            "structural header inventory")
    return files


def write_report(directory, table, rows):
    with (directory / ("install-" + table + ".csv")).open("w", newline="") as output:
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(COLUMNS[table])
        writer.writerows(rows)


def fingerprint(files, manifest):
    return digest("\n".join(f"{name} {manifest[name]}" for name in files).encode())


def read_deps(depfile, work, allowed, manifest, program=None):
    # Retain every staged include. Reject dependencies outside the explicitly
    # named SDK, Boost, the system toolchain and the compiler's resource dir.
    tokens = shlex.split(depfile.read_text().replace("\\\n", " ").split(":", 1)[1])
    paths = set()
    for token in tokens:
        path = (work / token).resolve()
        if path.is_relative_to(work):
            name = path.relative_to(work).as_posix()
            if program:
                require(not name.startswith("consumer/"), "unscoped consumer dependency " + name)
                name = name.removeprefix(f"clients/{program}/")
            require(name in manifest, "unknown staged dependency " + name)
            paths.add(name)
        else:
            require(any(path.is_relative_to(root) for root in allowed),
                    "unapproved dependency " + str(path))
            require("/intrusive/examples/" not in str(path) and
                    not re.search(r"/webcpp/(intrusive|hash|secure|config|container)\b", str(path)),
                    "ambient WebCPP dependency " + str(path))
    return sorted(paths)


def build(options):
    work = options.work.resolve()
    boost = options.boost.resolve()
    webcpp = options.webcpp.resolve()
    require(platform.system() == "Linux" and platform.machine() == "x86_64",
            "this control targets Linux x86-64")
    require(not any(work.is_relative_to(root) for root in (REF, webcpp, boost)),
            "work directory must be external")
    require("#define BOOST_VERSION 109300\n" in (boost / "boost/version.hpp").read_text(),
            "Boost 1.93 headers required")
    clients = programs()
    work.mkdir(parents=True)
    reports = work / "reports"
    reports.mkdir()
    (work / "run").mkdir()
    manifest = {}
    sources = inputs(webcpp)
    for name, source in sorted(sources.items()):
        if name.startswith("consumer/"):
            manifest[name] = digest(source.read_bytes())
            continue
        dest = work / name
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, dest)
        manifest[name] = digest(dest.read_bytes())
    for program in clients:
        stage_example(work, program, sources)
    write_report(reports, "manifest", manifest.items())
    env = {"PATH": "/usr/bin:/bin", "LANG": "C", "LC_ALL": "C"}
    records, dependencies = [], []
    log = ["CUT-010 linux-x86_64 boost=109300", " ".join(FLAGS)]
    for label, driver in zip(COMPILERS, (options.gcc, options.clang)):
        clang = label.startswith("clang")
        # Keep the C++ driver spelling when clang++ is a symlink to clang.
        cmd = [str(driver.absolute())]
        version = subprocess.check_output(cmd + ["--version"], env=env, text=True).splitlines()[0]
        require(re.search(r"\b" + label.split("-")[1] + r"\.", version), "compiler " + version)
        log.append(label + " " + version)
        allowed = [boost, Path("/usr/include"), Path("/usr/lib")]
        if clang:
            cmd += ["--target=x86_64-linux-gnu", "--sysroot=/", "--gcc-toolchain=/usr"]
            resource = subprocess.check_output(cmd + ["-print-resource-dir"], env=env, text=True)
            allowed.append(Path(resource.strip()).resolve() / "include")
        base = cmd + FLAGS + ["-isystem", str(boost)]
        staged = base + include_flags()
        # The full structural umbrella must parse with no example, Hash or Secure root.
        subprocess.run(staged + ["-fsyntax-only", "-x", "c++", "-"], check=True,
                       input="#include <webcpp/intrusive.hpp>\n", cwd=work, env=env, text=True)
        log.append(f"{label} standalone core compiled")
        for marker, roots, checks in visibility(manifest):
            subprocess.run(base + roots + ["-E", "-x", "c++", "-"],
                           check=True, input=checks, cwd=work, env=env, text=True,
                           stdout=subprocess.DEVNULL)
            log.append(f"{label} {marker}")
        for has_prefix, include, success in PROBES:
            probe = staged if has_prefix else base
            if include == "webcpp/hash.hpp":
                probe = probe + ["-Iproviders/include"]
            check = subprocess.run(probe + ["-E", "-x", "c++", "-"],
                                   input=f"#include <{include}>\n", cwd=work, env=env,
                                   stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
            if success:
                require(check.returncode == 0, check.stderr)
            else:
                require(check.returncode and any(
                    include in line and ("file not found" in line or "No such file" in line)
                    for line in check.stderr.splitlines()),
                        "missing-header control " + include)
            log.append(f"{label} prefix={int(has_prefix)} {include} " +
                       ("found" if success else "missing"))
        for mode in MODES:
            exceptions = "-fexceptions" if mode == "on" else "-fno-exceptions"
            flags = staged + [exceptions]
            macros = subprocess.check_output(flags + ["-E", "-dM", "-x", "c++", "-"],
                                             input="", cwd=work, env=env, text=True)
            require(("#define __cpp_exceptions " in macros) == (mode == "on"),
                    "unexpected exception mode " + mode)
            require(("#define __clang__ " in macros) == clang and "#define __GNUC__ " in macros,
                    "unexpected compiler " + label)
            log.append(f"{label} exceptions={mode} verified")
            extra = ["--ld-path=/usr/bin/ld"] if clang else []
            shim = []
            if mode == "off":
                subprocess.run(flags + ["-c", "support/throw_exception.cpp", "-o", "shim.o",
                                        "-MD", "-MF", "shim.d"], cwd=work, env=env, check=True)
                shim = read_deps(work / "shim.d", work, allowed, manifest)
                extra.append("shim.o")
            for program in clients:
                key = [label, mode, program]
                source = client_path(program)
                expected = client_path(program, "expected")
                command = base + include_flags(program) + [
                    exceptions, f"clients/{program}/{source}", "-MD", "-MF", "client.d", "-o", "client"] + extra
                subprocess.run(command, cwd=work, env=env, check=True)
                client_deps = read_deps(work / "client.d", work, allowed, manifest, program)
                files = sorted(set(client_deps + shim))
                check_paths(program, files)
                output = subprocess.check_output([work / "client"], cwd=work / "run", env=env,
                                                 timeout=30)
                require(digest(output) == manifest[expected], "output mismatch " + program)
                dependencies.append(key + ["|".join(files)])
                records.append(key + [manifest[source], manifest[expected], digest(output),
                                      digest((work / "client").read_bytes()),
                                      fingerprint(files, manifest), "pass"])
                print(*key, "pass", flush=True)
    write_report(reports, "results", records)
    write_report(reports, "deps", dependencies)
    for name in COLUMNS:
        filename = f"install-{name}.csv"
        log.append(digest((reports / filename).read_bytes()) + "  " + filename)
    (reports / "install-check.log").write_text("\n".join(log) + "\n")
    return reports


def table(directory, name):
    with (directory / f"install-{name}.csv").open(newline="") as stream:
        header, *rows = csv.reader(stream)
    require(header == COLUMNS[name] and all(len(row) == len(header) for row in rows),
            "invalid columns in " + name)
    return rows


def excerpts():
    # Join actual compiler dependencies to the guide's tagged listings.
    pattern = r"include::\{examples\}/([^\[\n]+\.[ch]pp)\[tag=([\w-]+)"
    snippets = {(doc.name, *match) for doc in (SOURCE / "doc").glob("*.adoc")
                for match in re.findall(pattern, doc.read_text())}
    require(all(re.fullmatch(r"(?:[\w-]+/)+[\w-]+\.[ch]pp", path) for _, path, _ in snippets),
            "invalid guide source path")
    with (REF / "evidence/snippets.csv").open() as stream:
        rows = list(csv.DictReader(stream))
    require(snippets == {(r["section"], r["source"], r["tag"]) for r in rows} and
            {r["program"] for r in rows} == set(programs()), "guide coverage")
    associations = set()
    for row in rows:
        name, tag = row["source"], row["tag"]
        body = (EXAMPLES / name).read_text()
        start, end = f"tag::{tag}[]", f"end::{tag}[]"
        require(body.count(start) == body.count(end) == 1 and body.index(start) < body.index(end)
                and digest(body.split(start)[1].split(end)[0].encode()) == row["sha256"],
                "snippet drift " + name)
        associations.add((row["program"], "consumer/" + name, tag, row["section"]))
    require(len(associations) == len(rows), "incomplete or duplicate excerpt")
    return associations


def valid_hash(value):
    return re.fullmatch("[0-9a-f]{64}", value) and value != "0" * 64


PROBES = [(present, "webcpp/intrusive/" + header, present)
          for header in ("frontier.hpp", "basic_tree.hpp",
                         "trees/operations.hpp", "trees/slots.hpp")
          for present in (True, False)]
PROBES.append((True, "webcpp/hash.hpp", False))


def verify(directory, webcpp):
    entries = table(directory, "manifest")
    manifest = dict(entries)
    require(len(manifest) == len(entries) and all(
        valid_hash(value) and not excluded(path) and ".." not in Path(path).parts and
        not path.startswith(("include/webcpp/hash", "include/webcpp/secure")) and
        Path(path).as_posix() == path and not path.startswith("include/webcpp/container") and
        path.startswith(("consumer/", "include/webcpp/", "providers/include/webcpp/hash/",
                         "providers/include/webcpp/secure", "support/")) for path, value in entries),
        "input manifest invalid")
    files = inputs(webcpp)
    current = {name: digest(path.read_bytes()) for name, path in files.items()}
    relevant = {name: value for name, value in entries if webcpp or
                name.startswith(("consumer/", "include/webcpp/intrusive"))}
    require(current == relevant, "input manifest drift")
    for name, path in files.items():
        if name.startswith(("consumer/", "include/webcpp/intrusive")):
            for header in re.findall(r'^\s*#\s*include\s*[<"](webcpp/[^">]+)', path.read_text(), re.M):
                require(not excluded("include/" + header) and
                        not header.startswith("webcpp/container"), "invalid dependency " + header)
    matrix = set(itertools.product(COMPILERS, MODES, programs()))
    results, deps = table(directory, "results"), table(directory, "deps")
    for label, rows in (("result", results), ("dependency", deps)):
        require(len(rows) == len(matrix) and {tuple(r[:3]) for r in rows} == matrix,
                label + " matrix incomplete or duplicated")
    paths = {tuple(r[:3]): r[3].split("|") for r in deps}
    snippets = excerpts()
    for compiler, mode, program, source, expected, output, binary, fingerprinted, status in results:
        client = client_path(program)
        files = paths[compiler, mode, program]
        require(files == sorted(set(files)) and set(files) <= manifest.keys() and
                client in files and any(p.startswith("include/webcpp/intrusive") for p in files) and
                ("support/throw_exception.cpp" in files) == (mode == "off") and
                all(path in files for owner, path, _, _ in snippets if program == owner) and
                fingerprint(files, manifest) == fingerprinted, "dependency mismatch " + program)
        check_paths(program, files)
        require(manifest[client] == source and status == "pass" and valid_hash(binary),
                "invalid result " + program)
        require(output == expected == manifest[client_path(program, "expected")],
                "output mismatch " + program)
    log = (directory / "install-check.log").read_text().splitlines()
    markers = [label for label, _, _ in visibility(manifest)]
    prefixes = [f"prefix={int(has_prefix)} {include} " + ("found" if success else "missing")
                for has_prefix, include, success in PROBES]
    require(len(log) == 2 + (4 + len(prefixes) + len(markers)) * len(COMPILERS) + len(COLUMNS) and
            log[:2] == ["CUT-010 linux-x86_64 boost=109300", " ".join(FLAGS)],
            "isolation toolchain flags")
    for compiler in COMPILERS:
        version = rf"^{compiler} .*\b{compiler.split('-')[1]}\.\d+"
        require(sum(bool(re.match(version, line)) for line in log) == 1,
                "isolation compiler metadata " + compiler)
        require(all(log.count(f"{compiler} {line}") == 1 for line in (
            *markers, "standalone core compiled", "exceptions=off verified",
            "exceptions=on verified",
            *prefixes)), "isolation controls " + compiler)
    for name in COLUMNS:
        filename = f"install-{name}.csv"
        require(digest((directory / filename).read_bytes()) + "  " + filename in log,
                "report checksum " + filename)
    print(f"CUT-010 pass. {len(programs())} clients, {len(matrix)} runs, "
          f"{len(snippets)} snippet associations, {len(entries)} staged files.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--verify", action="store_true")
    parser.add_argument("--reports", type=Path, default=REF / "evidence")
    parser.add_argument("--webcpp", type=Path)
    parser.add_argument("--boost", type=Path)
    parser.add_argument("--work", type=Path)
    parser.add_argument("--gcc", type=Path, default=Path("/usr/bin/g++"))
    parser.add_argument("--clang", type=Path)
    options = parser.parse_args()
    if not options.verify and not all((options.webcpp, options.boost, options.work, options.clang)):
        parser.error("build requires --webcpp --boost --work --clang")
    directory = options.reports if options.verify else build(options)
    verify(directory, options.webcpp)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        sys.exit(str(error))
