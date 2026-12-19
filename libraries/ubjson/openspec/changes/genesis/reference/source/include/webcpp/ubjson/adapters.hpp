// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_UBJSON_ADAPTERS_HPP
#define WEBCPP_UBJSON_ADAPTERS_HPP

// The shared Wire mapping of UBJSON: the binding and structural writer,
// direct typed parsing (parse_into, parser_for), view projection, the
// generic event handler of the push parser, the event writer for
// wire::forward, and the pull serializer with serialize. The Codecs
// integration is webcpp/ubjson/codecs.hpp, with the /webcpp/ubjson//codecs
// target.

#include <webcpp/ubjson/config.hpp>

#include <webcpp/ubjson/adapters/binding.hpp>
#include <webcpp/ubjson/adapters/event_writer.hpp>
#include <webcpp/ubjson/adapters/handler.hpp>
#include <webcpp/ubjson/adapters/parse_into.hpp>
#include <webcpp/ubjson/adapters/project.hpp>
#include <webcpp/ubjson/serializer.hpp>

#endif  // WEBCPP_UBJSON_ADAPTERS_HPP
