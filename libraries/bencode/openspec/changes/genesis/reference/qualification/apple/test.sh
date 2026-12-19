#!/bin/bash
# Copyright (c) 2026 WebCpp.org
# Distributed under the Boost Software License, Version 1.0.
# Build the pinned source snapshot using only the selected macOS toolchain.
set -euo pipefail
if [ "$(uname -s)" != Darwin ]; then
    echo "This check requires macOS and Apple Clang. No macOS result was recorded." >&2
    exit 2
fi

here=$(cd "$(dirname "$0")" && pwd -P)
cd "$here"
if ! xcode-select -p >/dev/null 2>&1; then
    echo "Install the Xcode Command Line Tools with xcode-select --install first." >&2
    exit 2
fi
unset CPATH CPLUS_INCLUDE_PATH C_INCLUDE_PATH CXXFLAGS CFLAGS LDFLAGS
unset BOOST_ROOT BOOST_BUILD_PATH BOOST_SOURCE BOOST_INCLUDEDIR BOOST_LIBRARYDIR B2_TOOLSET
unset WEBCPP_USER_CONFIG B2_USER_CONFIG B2_CXX B2_CXXFLAGS
export PYTHONDONTWRITEBYTECODE=1
sdk=$(xcrun --sdk macosx --show-sdk-path)
compiler=$(xcrun --sdk macosx --find clang++)
export PATH="$(dirname "$compiler"):$PATH"
export SDKROOT="$sdk"
export MACOSX_DEPLOYMENT_TARGET="$(sw_vers -productVersion | cut -d. -f1-2)"
export CXX=clang++ CC=clang
if ! command -v python3 >/dev/null || ! python3 -c 'import sys; sys.exit(sys.version_info < (3,9))'; then
    echo "Python 3.9 or newer is required to check the XML report." >&2
    exit 2
fi
results=$(mktemp -d "$here/Apple-Clang-results-XXXXXX")
echo "Results will be saved in $results"
work=$(mktemp -d "${TMPDIR:-/tmp}/webcpp-bencode.XXXXXX")
finish() {
    local rc=$?
    trap - EXIT
    cd "$here"
    if [ "$rc" = 0 ]; then
        echo "PASS" > "$results/status.txt"
    else
        echo "NOT QUALIFIED (exit $rc)" > "$results/status.txt"
        echo "The run did not qualify this build. See the logs in $results" >&2
    fi
    /usr/bin/ditto -c -k --keepParent "$results" "$results.zip" && echo "Report archive: $results.zip"
    if [ -d "$work" ]; then
        python3 -c 'import shutil,sys; shutil.rmtree(sys.argv[1])' "$work"
    fi
    exit "$rc"
}
trap finish EXIT

{
    echo "Bencode proposal 4afc773dd1b14ae17624462a0b760f1946592f43"
    echo "WebCPP 16a373ab9ceb012fd4167529ba007802ad18da2e"
    echo "Boost 1.93.0 and C++23"
    date -u
    sw_vers
    uname -sm
    xcode-select -p
    xcrun --sdk macosx --show-sdk-version
    echo "SDKROOT=$SDKROOT"
    echo "MACOSX_DEPLOYMENT_TARGET=$MACOSX_DEPLOYMENT_TARGET"
    command -v clang++
    clang++ --version
    clang++ -dumpmachine
    python3 --version
} | tee "$results/environment.txt"
echo "Checking the selected compiler and standard library"
cat > "$work/probe.cpp" <<'CPP'
#include <iostream>
#include <memory_resource>
#include <version>
#if !defined(__APPLE__) || !defined(__apple_build_version__) || !defined(_LIBCPP_VERSION)
#error Apple Clang and libc++ are required
#endif
int main() {
    std::pmr::monotonic_buffer_resource resource;
    std::cout << "Apple build " << __apple_build_version__ << ", libc++ " << _LIBCPP_VERSION
              << ", __cplusplus " << __cplusplus << '\n';
}
CPP
clang++ -std=c++23 "$work/probe.cpp" -o "$work/probe" 2>&1 | tee "$results/probe.log"
"$work/probe" | tee -a "$results/environment.txt"
echo "Checking and extracting sources"
shasum -a 256 -c sources.sha256 | tee "$results/archive.log"
tar -xzf "$here/sources.tar.gz" -C "$work"
cd "$work"
(cd reference/source && shasum -a 256 -c ../qualification/mapping/sources.sha256) > "$results/sources.log"
echo "Building B2 from source. This may take a few minutes."
(cd boost/tools/build && sh bootstrap.sh clang) > "$results/bootstrap.log" 2>&1
boost/tools/build/b2 -v | tee -a "$results/environment.txt"
python3 -B "$here/qualify.py" "$results" 2>&1 | tee "$results/summary.txt"
