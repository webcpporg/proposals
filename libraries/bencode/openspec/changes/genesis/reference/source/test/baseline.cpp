// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The seven example programs of the approved reference in one translation
// unit with the Wire-based headers. Since that reference they changed only
// in the spelling the lint asks for (braces, const locals, internal linkage,
// parameter names, spelled default arguments, static callbacks that use no
// state); what they call and what they print stayed the same. Their own
// registrations also run them against their .expected transcripts.

//
// Each program's main becomes an ordinary function whose original body is a
// nested block, followed here by an explicit return: the programs stay
// untouched and no function falls off its end.

#include <webcpp/bencode.hpp>
#include <webcpp/bencode/codecs.hpp>

#include <boost/container/vector.hpp>
#include <boost/describe.hpp>
#include <boost/multi_index/member.hpp>
#include <boost/multi_index/ordered_index.hpp>
#include <boost/multi_index/sequenced_index.hpp>
#include <boost/multi_index_container.hpp>
#include <boost/system/error_code.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

// NOLINTNEXTLINE(readability-identifier-naming): renames the example's main
#define main(...) baseline_inspect(__VA_ARGS__) {
// NOLINTNEXTLINE(bugprone-suspicious-include): the example program itself is under test
#include "../example/inspect.cpp"
return 0;
}
#undef main

// NOLINTNEXTLINE(readability-identifier-naming): renames the example's main
#define main(...) baseline_torrent(__VA_ARGS__) {
// NOLINTNEXTLINE(bugprone-suspicious-include): the example program itself is under test
#include "../example/torrent.cpp"
return 0;
}
#undef main

// NOLINTNEXTLINE(readability-identifier-naming): renames the example's main
#define main(...) baseline_dht(__VA_ARGS__) {
// NOLINTNEXTLINE(bugprone-suspicious-include): the example program itself is under test
#include "../example/dht.cpp"
return 0;
}
#undef main

// NOLINTNEXTLINE(readability-identifier-naming): renames the example's main
#define main(...) baseline_events(__VA_ARGS__) {
// NOLINTNEXTLINE(bugprone-suspicious-include): the example program itself is under test
#include "../example/events.cpp"
return 0;
}
#undef main

// NOLINTNEXTLINE(readability-identifier-naming): renames the example's main
#define main(...) baseline_records(__VA_ARGS__) {
// NOLINTNEXTLINE(bugprone-suspicious-include): the example program itself is under test
#include "../example/records.cpp"
return 0;
}
#undef main

// NOLINTNEXTLINE(readability-identifier-naming): renames the example's main
#define main(...) baseline_mapping(__VA_ARGS__) {
// NOLINTNEXTLINE(bugprone-suspicious-include): the example program itself is under test
#include "../example/mapping.cpp"
return 0;
}
#undef main

// NOLINTNEXTLINE(readability-identifier-naming): renames the example's main
#define main(...) baseline_codecs(__VA_ARGS__) {
// NOLINTNEXTLINE(bugprone-suspicious-include): the example program itself is under test
#include "../example/codecs.cpp"
return 0;
}
#undef main
