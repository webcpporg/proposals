// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// A GNU gettext catalogue in its binary form, built in memory, so that the locale test needs no
// file and no msgfmt.

#ifndef WEBCPP_TEST_JSON_SCHEMA_MO_HPP
#define WEBCPP_TEST_JSON_SCHEMA_MO_HPP

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace webcpp::test {

// A .mo catalogue: the magic, revision 0, the count, the two string tables and an empty hash
// table, then the sorted originals and their translations, each NUL-terminated. Little-endian, as
// every target here is. An original with a context is the context, '\x04', then the msgid. The
// header, the translation of the empty msgid, names UTF-8: Boost.Locale refuses a catalogue
// without its encoding.
inline std::vector<char> mo(std::vector<std::pair<std::string, std::string>> entries) {
    entries.emplace_back("", "Content-Type: text/plain; charset=UTF-8\n");
    std::ranges::sort(entries);
    const auto n = static_cast<std::uint32_t>(entries.size());
    const std::uint32_t originals = 28;
    const std::uint32_t translations = originals + (8 * n);
    const std::uint32_t text = translations + (8 * n);
    std::vector<std::uint32_t> words{0x950412deU, 0, n, originals, translations, 0, text};
    std::string strings;
    std::vector<std::uint32_t> table;
    for (const bool translated : {false, true}) {
        for (const auto& e : entries) {
            const std::string& s = translated ? e.second : e.first;
            table.push_back(static_cast<std::uint32_t>(s.size()));
            table.push_back(text + static_cast<std::uint32_t>(strings.size()));
            strings += s;
            strings.push_back('\0');
        }
    }
    words.insert(words.end(), table.begin(), table.end());
    std::vector<char> out(words.size() * sizeof(std::uint32_t));
    std::memcpy(out.data(), words.data(), out.size());
    out.insert(out.end(), strings.begin(), strings.end());
    return out;
}

}  // namespace webcpp::test

#endif  // WEBCPP_TEST_JSON_SCHEMA_MO_HPP
