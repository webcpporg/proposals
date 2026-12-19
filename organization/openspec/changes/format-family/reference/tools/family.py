# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Generate the reversible format-family facade library.

The facade owns no symbol of a format. Each header declares one namespace
alias, webcpp::<family>::<entry> = ::webcpp::<library>, and includes only that
library's convenience header. Changing FAMILY or an entry spelling is a
regeneration, never an edit: the generated tree is not edited by hand.
"""

import argparse
from pathlib import Path

LICENCE_CPP = """// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)
"""
LICENCE_JAM = "\n".join("#" + line[2:] for line in LICENCE_CPP.splitlines()) + "\n"


def entries(ub_entry):
    """(entry spelling, owning library, convenience header, b2 target) in a fixed order."""
    return [
        ("bencode", "bencode", "webcpp/bencode.hpp", "/webcpp/bencode//bencode"),
        ("cbor", "cbor", "webcpp/cbor.hpp", "/webcpp/cbor//cbor"),
        ("message_pack", "message_pack", "webcpp/message_pack.hpp", "/webcpp/message_pack//message_pack"),
        ("bson", "bson", "webcpp/bson.hpp", "/webcpp/bson//bson"),
        (ub_entry, "ubjson", "webcpp/ubjson.hpp", "/webcpp/ubjson//ubjson"),
        ("csv", "csv", "webcpp/csv.hpp", "/webcpp/csv//csv"),
    ]


def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text)


GUARDS = {
    "bencode": "WEBCPP_BENCODE_CONFIG_HPP",
    "cbor": "WEBCPP_CBOR_CONFIG_HPP",
    "message_pack": "WEBCPP_MESSAGE_PACK_CONFIG_HPP",
    "bson": "WEBCPP_BSON_CONFIG_HPP",
    "ubjson": "WEBCPP_UBJSON_CONFIG_HPP",
    "csv": "WEBCPP_CSV_CONFIG_HPP",
}


def write_tests(root, family, items):
    test = root / "test"
    lines = [LICENCE_JAM, "import webcpp ;", "",
             f"project : requirements <library>/webcpp/{family}//{family} ;",
             "webcpp.targets native emscripten wasip2 wasip3 ;"]
    for entry, library, header, _ in items:
        others = "\n".join(f"#ifdef {GUARDS[o]}\n#error <webcpp/{family}/{entry}.hpp> imported {o}\n#endif"
                           for _, o, _, _ in items if o != library)
        write(test / f"alias_{entry}.cpp", f"""{LICENCE_CPP}
// The {family} spelling of {library} names the same entities and imports no other format.

#include <webcpp/{family}/{entry}.hpp>

{others}

#include <type_traits>

namespace fam = webcpp::{family}::{entry};

static_assert(std::is_same_v<fam::errc, ::webcpp::{library}::errc>);

int main() {{
    // Argument-dependent lookup finds the owner's make_error_code through the alias.
    auto ec = make_error_code(fam::errc{{}});
    return ec.category().name() == ::webcpp::{library}::make_error_code(::webcpp::{library}::errc{{}}).category().name() ? 0 : 1;
}}
""")
        lines.append(f"webcpp.run alias_{entry} : alias_{entry}.cpp : <library>/webcpp/{family}//{entry} ;")
    if any(library == "bencode" for _, library, _, _ in items):
        write(test / "bencode_units.hpp", f"""{LICENCE_CPP}
#ifndef WEBCPP_{family.upper()}_TEST_BENCODE_UNITS_HPP
#define WEBCPP_{family.upper()}_TEST_BENCODE_UNITS_HPP

#include <webcpp/{family}/bencode.hpp>

#include <boost/describe.hpp>

#include <cstdint>
#include <string>
#include <string_view>

namespace app {{
struct file_entry {{
    std::string name;
    std::uint64_t size{{}};
    bool operator==(file_entry const&) const = default;
}};
BOOST_DESCRIBE_STRUCT(file_entry, (), (name, size))
}}  // namespace app

// A specialization declared through the family alias is the owner's specialization.
template <>
inline constexpr std::string_view
    webcpp::{family}::bencode::adapters::field_name<&app::file_entry::size> = "length";

std::string encode_in_second_unit(app::file_entry const& value);

#endif
""")
        write(test / "bencode_units.cpp", f"""{LICENCE_CPP}
// Two translation units share the alias, the specialization and the owner's templates.

#include "bencode_units.hpp"

#include <boost/core/lightweight_test.hpp>

namespace be = webcpp::{family}::bencode;

int main() {{
    app::file_entry const value{{"demo", 42}};
    boost::system::error_code ec;
    auto const here = be::serialize(value, ec);
    BOOST_TEST(!ec);
    BOOST_TEST_EQ(here, "d6:lengthi42e4:name4:demoe");
    BOOST_TEST_EQ(encode_in_second_unit(value), here);
    // The owner's spelling sees the specialization made through the alias.
    BOOST_TEST_EQ((::webcpp::bencode::adapters::field_name<&app::file_entry::size>), "length");
    // The owner's output cursor is reachable through the alias; the serializer
    // still finds application overloads by argument-dependent lookup.
    auto cursor = be::bencode_cursor(value);
    (void)cursor;
    app::file_entry back{{}};
    be::parse_into(back, here, ec);
    BOOST_TEST(!ec);
    BOOST_TEST(back == value);
    return boost::report_errors();
}}
""")
        write(test / "bencode_second_unit.cpp", f"""{LICENCE_CPP}
#include "bencode_units.hpp"

std::string encode_in_second_unit(app::file_entry const& value) {{
    boost::system::error_code ec;
    return ::webcpp::bencode::serialize(value, ec);
}}
""")
        write(test / "negative/reopen_alias.cpp", f"""{LICENCE_CPP}
// A namespace alias cannot be reopened; specializations use qualified names.

#include <webcpp/{family}/bencode.hpp>

namespace webcpp::{family}::bencode {{
int reopened = 0;
}}

int main() {{}}
""")
        lines.append(f"webcpp.run bencode_units : bencode_units.cpp bencode_second_unit.cpp : <library>/webcpp/{family}//bencode ;")
        lines.append(f"webcpp.compile-fail negative_reopen_alias : negative/reopen_alias.cpp : <library>/webcpp/{family}//bencode ;")
    write(test / "Jamfile", "\n".join(lines) + "\n")


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--family", default="data_formats")
    cli.add_argument("--ub-entry", default="ubjson")
    cli.add_argument("out", type=Path)
    opts = cli.parse_args()
    family, upper = opts.family, opts.family.upper()
    root = opts.out
    items = entries(opts.ub_entry)

    write(root / "include/webcpp" / family / "config.hpp", f"""{LICENCE_CPP}
#ifndef WEBCPP_{upper}_CONFIG_HPP
#define WEBCPP_{upper}_CONFIG_HPP

#include <webcpp/config.hpp>

#endif  // WEBCPP_{upper}_CONFIG_HPP
""")
    write(root / f"include/webcpp/{family}.hpp", f"""{LICENCE_CPP}
#ifndef WEBCPP_{upper}_HPP
#define WEBCPP_{upper}_HPP

/** @file
    The {family} family groups WebCPP's data formats under one spelling.

    This convenience header deliberately includes no format: including one
    format must never import the others. Include the header of each format
    you use, for example <webcpp/{family}/bencode.hpp>.
*/

#include <webcpp/{family}/config.hpp>

#endif  // WEBCPP_{upper}_HPP
""")
    for entry, library, header, _ in items:
        guard = f"WEBCPP_{upper}_{entry.upper()}_HPP"
        write(root / "include/webcpp" / family / f"{entry}.hpp", f"""{LICENCE_CPP}
#ifndef {guard}
#define {guard}

#include <webcpp/{family}/config.hpp>

#include <{header}>

namespace webcpp::{family} {{

/** The {library} library under the {family} family spelling.

    A namespace alias: every symbol keeps its single owner, ::webcpp::{library}.
    Argument-dependent lookup, specializations and diagnostics name the owner.
    An alias cannot be reopened: declare specializations with a qualified
    name, for example through this alias, never by reopening the namespace.
*/
namespace {entry} = ::webcpp::{library};

}}  // namespace webcpp::{family}

#endif  // {guard}
""")
    targets = "\n".join(
        f"alias {entry} : : : : <library>{family} <library>{target} ;" for entry, _, _, target in items)
    write(root / "build.jam", f"""{LICENCE_JAM}
project /webcpp/{family} ;

# The family itself depends on no format.
alias {family} : : : : <include>include <library>/webcpp/config//config ;

# One target per format: a program that uses one format links only that one.
{targets}
""")
    write_tests(root, family, items)
    print(f"generated {family} facade with entries: " + ", ".join(e for e, *_ in items))


if __name__ == "__main__":
    main()
