# API documentation qualification

The WebCPP reference driver read all 36 headers, including the optional
Codecs adapter, in one C++20 translation unit. The initial strict MrDocs
run found 136 documentation issues. The corrections document the parser
states and events, individual budgets, arguments, return values and
progress counters. Six briefs then needed shortening for the project
comment checker.

On 17 December 2026 the final run of `tools/doc/reference.py` returned
zero without diagnostics. The driver ran MrDocs with warnings as errors
and checked comments with Clang. Its AsciiDoc output contained 443
sections after removing the global and WebCPP namespace wrappers.
Overloads and individual members can have their own sections.

| Check | Result |
| --- | --- |
| Aggregate translation unit | 36 of 36 headers |
| MrDocs and the WebCPP comment checker | Passed with the shared settings |
| Asciidoctor and both WebCPP extensions | Passed with failure level INFO |
| WebCPP rendered page check | Passed |
| Internal reference links | 2,332 resolved, no duplicate IDs |
| Declaration links | 440 valid header paths and line numbers in the local source |

The declaration links lead to 26 headers. The umbrella, configuration,
list and dictionary forwarding headers and the six internal headers add
no separately linked public declarations. Local rendering exercises the
API page in isolation. Integration into the superproject's documentation
build and published site belongs to the implementation step.

## Reproduce the strict reference

Use the [documented checkout](../../source/README.md) with Config, Codecs
and Secure, Boost 1.92.0 and Linux x86-64. Set `WEBCPP_ROOT` and
`BOOST_ROOT` to absolute paths. The [project installer](https://github.com/webcpporg/webcpp/blob/fe6c56028143a4901e2781f652287047a20e6b9e/tools/ci/actions/mrdocs/install.sh)
pins MrDocs 2026.9.29 (version 0.8.0), archive SHA-256
`9d96e42f303046fb0b221aa9071eabccc40b9683e0b7af2b02a929d15476ca6a`.
Set `MRDOCS` to its executable. Use a native `clang++` on PATH.
This run used Clang 23.1.0 from WASI SDK 34.0 through a `clang++` wrapper
passing `--no-default-config --target=x86_64-linux-gnu` and the host
libstdc++ 14 headers.

Run from `reference/source` in a shell with those variables set.

```sh
set -e
work=$(mktemp -d)
mkdir -p "$work/libs/bencode"
cp -R include "$work/libs/bencode/"
python3 "$WEBCPP_ROOT/tools/doc/reference.py" \
    --library bencode --std 20 --root "$work" \
    --output "$work/out/reference.adoc" \
    --mrdocs "$MRDOCS" --clang "$(command -v clang++)" \
    --include "$WEBCPP_ROOT/libs/config/include" \
    --include "$WEBCPP_ROOT/libs/codecs/include" \
    --include "$WEBCPP_ROOT/libs/secure/include" \
    --include "$BOOST_ROOT"
grep -c '^#include ' "$work/out/aggregate.cpp"
grep -c '^\[#' "$work/out/reference.adoc"
```

## Render and check the API page

The isolated render used Node 24.22.3, the project's locked Asciidoctor
4.1.0 and highlight.js 11.12.0. The following commands use a minimal
page wrapper. Navigation text and links added by a local package can
change the total link count.

```sh
mkdir -p "$work/render"
cp "$WEBCPP_ROOT"/tools/doc/package*.json "$work/render/"
cp "$WEBCPP_ROOT/tools/doc/highlighter.mjs" "$work/render/"
cp "$WEBCPP_ROOT/tools/doc/postprocess.mjs" "$work/render/"
cp "$work/out/reference.adoc" "$work/render/generated.adoc"
cd "$work/render"
npm ci --ignore-scripts --no-audit --no-fund
cat > api.adoc <<'PAGE'
= WebCPP Bencode API
:toc: left
:toclevels: 1

include::generated.adoc[]
PAGE
node node_modules/asciidoctor/bin/asciidoctor \
    -r "$PWD/highlighter.mjs" -r "$PWD/postprocess.mjs" \
    -v --failure-level INFO -S safe \
    -a source-highlighter=hljs-static -a source-language=cpp \
    -a 'webfonts!' -a reproducible -a nofooter -o api.html api.adoc
python3 "$WEBCPP_ROOT/tools/doc/doc-check.py" --rendered api.html
```
