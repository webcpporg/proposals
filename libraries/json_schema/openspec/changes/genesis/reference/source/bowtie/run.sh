#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

# Builds the harness's container, sends it Bowtie's smoke test, then the official suite of each
# draft, and fails unless the tests that fail are those of the draft's known failures; then the
# suite's annotation tests, none of which may fail. b2 runs it (Jamfile), from any directory:
# run.sh <the superproject's root>.
#
# It needs Bowtie at the version README.md pins, and Docker or Podman, which Bowtie chooses in
# that order, or as BOWTIE_ENGINE says. The context is staged under bin/, so that nothing else of
# the superproject is sent to the engine, and a report of each draft is left beside it.

set -euo pipefail

root=$(cd "$1" && pwd)
here="${root}/libs/json_schema/bowtie"
suite="${root}/third_party/libs/JSON-Schema-Test-Suite"
image=localhost/webcpp-json-schema

pinned=$(sed -n 's/^Bowtie: //p' "${here}/README.md")
installed=$(bowtie --version | sed 's/^[^0-9]*//')
if [ "${installed}" != "${pinned}" ]; then
    echo "run.sh: Bowtie is ${installed}, and bowtie/README.md pins it: ${pinned}" >&2
    exit 1
fi
engine=${BOWTIE_ENGINE:-$(command -v docker > /dev/null && echo docker || echo podman)}
export BOWTIE_ENGINE="${engine}"

python3 "${here}/suite_test.py"

work="${root}/bin/json_schema-bowtie"
rm -rf "${work}"
mkdir -p "${work}/context/include"
for library in json_schema lexical idna document config; do
    cp -R "${root}/libs/${library}/include/." "${work}/context/include/"
done
cp "${here}/Dockerfile" "${here}/bowtie_webcpp.cpp" "${root}/tools/boost_json.cpp" \
    "${work}/context/"
sha256=$(sed -n 's/^sha256=//p' "${root}/tools/ci/actions/boost/install.sh")
"${engine}" build --tag "${image}" --build-arg "BOOST_SHA256=${sha256}" "${work}/context"

bowtie smoke -i "${image}"
status=0
for draft in draft2020-12 draft2019-09 draft7 draft6 draft4; do
    cases="${work}/${draft}.cases.jsonl"
    report="${work}/${draft}.report.jsonl"
    python3 "${here}/suite.py" cases "${suite}" "${draft}" > "${cases}"
    # Bowtie's own status says that it ran; the comparison judges the answers.
    bowtie run -i "${image}" --dialect "${draft#draft}" "${cases}" > "${report}"
    echo "${draft}:"
    python3 "${here}/suite.py" compare "${cases}" "${report}" \
        "${root}/libs/json_schema/test/known_failures/${draft}.json" || status=1
done
for draft in 2020-12 2019-09; do
    report="${work}/annotations-${draft}.report.jsonl"
    bowtie annotation-suite -i "${image}" --dialect "${draft}" "${suite}/annotations/tests" \
        > "${report}"
    echo "annotations, ${draft}:"
    python3 "${here}/suite.py" annotations "${report}" || status=1
done
exit "${status}"
