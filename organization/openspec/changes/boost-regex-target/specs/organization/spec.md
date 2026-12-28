## MODIFIED Requirements

### Requirement: Build: The aggregates and the explicit targets
The Jamroot SHALL declare the aggregates `test`, `example`, `doc` and `install` over the registered libraries' directories, the notfile targets `declared-targets`, `declared-lanes`, `site`, `site-serve`, `check-release`, `whats-new` and `dist` (the site targets when `site/` is checked out, else `site` and `site-serve` stop with "site/, the site's repository (webcpporg/webcpporg.github.io), is not checked out ... git submodule update --init site"), and the explicit targets `boost_version`, `throw_exception`, `boost_json`, `boost_regex`, `boost_url`, `boost_charconv`, `boost_locale`, `node-test` and `emscripten-reference`. The Jamroot MUST NOT declare a Cobalt target, nor an alias to one: each of Cobalt's targets has one name, under `/webcpp/cobalt`. `declared-targets` and `declared-lanes` MUST read only Jamfiles and need neither Boost nor Node: they leave the Boost check out with `<webcpp-boost-check>off`, as every target that compiles nothing does.

#### Scenario: declared-targets needs no Boost
- **WHEN** `b2 -d0 declared-targets` runs on a CI job that installed no Boost
- **THEN** it prints the `<library> <target>` pairs and nothing else

#### Scenario: The site is not checked out
- **WHEN** `b2 site` runs without `site/Jamfile`
- **THEN** it stops with the message that `site/` is not checked out and the command `git submodule update --init site`

#### Scenario: No Cobalt target at the root
- **WHEN** a program names `/webcpp//boost_cobalt` or `/webcpp//boost_cobalt_io_ssl`
- **THEN** b2 stops with "Unable to find file or target named" and that name, and the program names `/webcpp/cobalt//cobalt` or `/webcpp/cobalt//cobalt_ssl` instead

## ADDED Requirements

### Requirement: Build: Boost.Regex in one configuration
The Jamroot SHALL provide `/webcpp//boost_regex`, a header-only alias whose usage requirements are `<library>/boost//headers` and Boost.Regex's configuration: `BOOST_REGEX_MAX_BLOCKS` at 1024, Boost's default, the ceiling of 4 MiB webcpp::json_schema states for one search's backtracking stack, and the block cache either Boost's synchronised cache or turned off with `BOOST_REGEX_MAX_CACHE_BLOCKS=0`, as json_schema's threads test under ThreadSanitizer proves. A library that includes `<boost/regex.hpp>` MUST name `<library>/webcpp//boost_regex` in its target's usage requirements and MUST NOT define Boost.Regex's macros itself nor name `/boost//regex`, so that every translation unit of a program sees one configuration. The cap is not above json_schema's step budget for every pattern, and no finite value is: a library that searches with Boost.Regex MUST treat the cap as a limit a search may reach, which Boost reports as `error_stack` with exceptions and which ends the program without them. The Jamroot's comment SHALL name the measurement and the test each value comes from.

#### Scenario: One configuration in every translation unit
- **WHEN** a program names `/webcpp//boost_regex` and two of its translation units include `<boost/regex.hpp>`
- **THEN** both see the same `BOOST_REGEX_MAX_BLOCKS` and the same cache configuration, the Jamroot's

#### Scenario: A search reaches the cap
- **WHEN** json_schema searches `^(?:a|ab)*$` over 100,000 `a` with its default step budget, natively and with exceptions
- **THEN** the search ends at Boost's block cap, before the budget, and json_schema answers `limit`

#### Scenario: Nothing is compiled
- **WHEN** a program names `/webcpp//boost_regex`
- **THEN** no library of Boost.Regex is built or linked, and no Boost source tree is needed
