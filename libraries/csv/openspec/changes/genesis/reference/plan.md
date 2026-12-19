# Implementation plan

Each step names the observable requirement first, then the code under [the tree](source) and
the test that checks it. Run the tests from a superproject with `b2 exception-handling=on,off
libs/csv/test libs/csv/example`.

## Task 1. The grammar and its readers

1. Record every RFC 4180 choice in [options.hpp](source/include/webcpp/csv/options.hpp) and
   every failure in [error.hpp](source/include/webcpp/csv/error.hpp) (C01, C22).
2. Write one recognizer, [machine.hpp](source/include/webcpp/csv/detail/machine.hpp), with
   the budgets checked byte by byte; check it with the fixtures F1, F2 and X-01 to X-37 in
   [grammar.cpp](source/test/grammar.cpp) (C02, C04 to C07).
3. Step it from [basic_parser.hpp](source/include/webcpp/csv/basic_parser.hpp) and check
   every split and truncation in [streaming.cpp](source/test/streaming.cpp) (C03).
4. Step it from [cursor.hpp](source/include/webcpp/csv/cursor.hpp) and the index builder of
   [views/index.hpp](source/include/webcpp/csv/views/index.hpp); check them in
   [cursor.cpp](source/test/cursor.cpp) and [views.cpp](source/test/views.cpp) (C08, C09).

## Task 2. The writers

1. Write [encoder.hpp](source/include/webcpp/csv/encoder.hpp) with exact quoting and call
   validation; check it in [encoder.cpp](source/test/encoder.cpp) (C10).
2. Map events in [adapters/events.hpp](source/include/webcpp/csv/adapters/events.hpp) and
   [wire_cursor.hpp](source/include/webcpp/csv/wire_cursor.hpp), and forward them with
   [adapters/event_writer.hpp](source/include/webcpp/csv/adapters/event_writer.hpp); check
   them in [bridge.cpp](source/test/bridge.cpp) (C11, C12).

## Task 3. Typed tables

1. Bind CSV to Wire in [adapters/binding.hpp](source/include/webcpp/csv/adapters/binding.hpp)
   and refuse the other shapes at compile time ([negative](source/test/negative)) (C13).
2. Read with [adapters/parse_into.hpp](source/include/webcpp/csv/adapters/parse_into.hpp) and
   [adapters/project.hpp](source/include/webcpp/csv/adapters/project.hpp); write with
   [adapters/writer.hpp](source/include/webcpp/csv/adapters/writer.hpp) and
   [serializer.hpp](source/include/webcpp/csv/serializer.hpp); check them in
   [mapping.cpp](source/test/mapping.cpp) and [serializer.cpp](source/test/serializer.cpp)
   (C14 to C18).
3. Add [codecs.hpp](source/include/webcpp/csv/codecs.hpp), checked in
   [codecs.cpp](source/test/codecs.cpp) (C19), and the property tests of
   [differential.cpp](source/test/differential.cpp).
4. Add [media_type.hpp](source/include/webcpp/csv/media_type.hpp) and
   [fragment.hpp](source/include/webcpp/csv/fragment.hpp), checked in
   [interop.cpp](source/test/interop.cpp) (C20, C21).

## Task 4. Qualification

1. Run the lanes of [the status](STATUS.md); record every count from B2's log.
2. Build the guide from [doc/csv.adoc](source/doc/csv.adoc); every snippet is an example whose
   transcript B2 compares.
3. Measure in release mode only with [bench/run.sh](source/bench/run.sh).
4. Bring the open questions O1 to O8 of the design to the owner.
