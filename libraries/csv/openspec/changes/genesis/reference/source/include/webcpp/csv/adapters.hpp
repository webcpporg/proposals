// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_CSV_ADAPTERS_HPP
#define WEBCPP_CSV_ADAPTERS_HPP

// The Wire binding of CSV: the typed mapping (parse_into, project,
// serialize and the serializer), the generic event mapping for push parsing
// and the event writer for wire::forward. The Codecs integration is
// webcpp/csv/codecs.hpp, which also needs the /webcpp/csv//codecs target.

#include <webcpp/csv/config.hpp>

#include <webcpp/csv/adapters/binding.hpp>
#include <webcpp/csv/adapters/event_writer.hpp>
#include <webcpp/csv/adapters/events.hpp>
#include <webcpp/csv/adapters/options.hpp>
#include <webcpp/csv/adapters/parse_into.hpp>
#include <webcpp/csv/adapters/project.hpp>
#include <webcpp/csv/adapters/writer.hpp>
#include <webcpp/csv/serializer.hpp>

#endif  // WEBCPP_CSV_ADAPTERS_HPP
