# Boost.Regex in one configuration: status

Written 2026-12-06. Draft: the owner's decisions are recorded, nothing is built.

## Decisions it records

- 2026-11-29 and 2026-12-03: Boost.Regex's configuration is shared by every user through one
  superproject target; `BOOST_REGEX_MAX_BLOCKS` is set so that json_schema's step budget ends a
  search before the cap (json_schema's genesis, D5).
- 2026-12-06: the block cache is synchronised or off, the threads test under ThreadSanitizer and
  AddressSanitizer decides; the target is the organization's change, in a pull request of its
  own.

## Where things stand on the superproject

Read on 2026-12-06 at `webcpporg/webcpp` `f724089`:

- the Jamroot's `explicit` list is `boost_version throw_exception boost_json boost_url
  boost_charconv boost_locale node-test emscripten-reference` and the aggregates; no
  `boost_regex`;
- no library names Boost.Regex (`git grep -n 'boost/regex' libs` finds only lexical's include
  boundary that forbids it);
- `tools/ci/matrix.py`'s `OWN_LANE_PACKAGES` holds crypto's, secure's and codecs' sanitizer
  lanes, the model of D3.

## How to resume

Do `tasks.md` in order once json_schema's task 1.4b has measured the cap and run the threads
test; or merge the target first with the values marked "to be measured", as `tasks.md` allows.
