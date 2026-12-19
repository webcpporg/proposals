# WebCPP Bencode on Apple Clang

This offline package tests the reference proposal on your Mac. It has no
prebuilt B2 or library binaries. It uses Apple's selected compiler, macOS
SDK and libc++. It downloads nothing and leaves your checkout untouched.

## Run

Use a recent Xcode or Command Line Tools installation with C++23 support
and Python 3.9 or newer. The project's Apple CI target uses macOS 15.
Unzip the archive in Downloads, then run this command in Terminal.

```sh
bash "$HOME/Downloads/WebCPP-Bencode-Mac/test.sh"
```

If you extracted the directory somewhere else, give Bash the actual path
to test.sh. Running may take several minutes. The first step verifies
macOS and the Apple compiler. It then builds B2 from source and runs
the WebCPP suite with up to four jobs. All build files are temporary.

## Check the result

The script creates a new Apple-Clang-results-XXXXXX directory and an
archive of that directory alongside test.sh. Review status.txt and
summary.txt. The report/bencode.html page gives the breakdown. Errors from
the compiler and the B2 engine appear in build.log or bootstrap.log.
The directory includes the compiler, target and SDK versions, the XML
build log and the reference matrix. Reports can contain local file paths.
Nothing is uploaded. If you want help interpreting the results, share the
report archive or the relevant log excerpts.

A pass requires all 59 applicable registrations with exceptions and all
60 without. These include examples, runtime checks, standalone headers
and positive and negative compilation checks. One configuration probe is
forced off and counted only once. Other target rows in matrix.csv stay
unverified because this run measures only the native Apple configuration.
The suite does not run benchmarks.

## Source manifest

- WebCPP Bencode reference in proposals at 4afc773dd1b14ae17624462a0b760f1946592f43
- WebCPP build tooling at 16a373ab9ceb012fd4167529ba007802ad18da2e
- WebCPP Config at 9c1e5fdaef895f885fc06f8ae1f209caa579fe2d
- WebCPP Codecs at 9b98b9f1f0c97661f8cf8ff72c9808b5ec97cc3b
- WebCPP Secure at 317ff017bd500b60a46ba947db253089faa50321
- Boost 1.93.0 headers and Boost.Build 5.6.2 sources

The included sources are the subset used for native validation. The
source archive contains the license notices and the original Bencode
test manifest. The script checks the archive and verifies the Bencode
test, example and header digests before building.

## Assemble the kit from a checkout

Run the commands below from this directory. Set `WEBCPP` to a superproject
checkout with Config, Codecs and Secure initialized at the revisions above.
Set `BOOST` to an extracted Boost 1.93.0 distribution. Use absolute paths.
The original Bencode revision and superproject commit must be present
locally. The kit includes no Git metadata or previously built B2 executable.

```bash
set -euo pipefail
proposals=$(git rev-parse --show-toplevel)
reference=libraries/bencode/openspec/changes/genesis/reference
revision=4afc773dd1b14ae17624462a0b760f1946592f43
super=16a373ab9ceb012fd4167529ba007802ad18da2e
work=$(mktemp -d)
kit="$work/WebCPP-Bencode-Mac"
tree="$work/tree"
mkdir -p "$kit" "$tree"/{webcpp,reference,boost/tools/build}
git -C "$proposals" archive "$revision:$reference" matrix.py source \
    qualification/mapping/sources.sha256 | tar xf - -C "$tree/reference"
git -C "$WEBCPP" archive "$super" Jamroot LICENSE_1_0.txt tools third_party/Jamfile \
    | tar xf - -C "$tree/webcpp"
for name in config codecs secure; do
    rev=$(git -C "$WEBCPP" rev-parse "$super:libs/$name")
    mkdir -p "$tree/webcpp/libs/$name"
    git -C "$WEBCPP/libs/$name" archive "$rev" include build.jam LICENSE_1_0.txt \
        | tar xf - -C "$tree/webcpp/libs/$name"
done
grep -Eq '^#define BOOST_VERSION 109300$' "$BOOST/boost/version.hpp"
cp -R "$BOOST/boost" "$BOOST/LICENSE_1_0.txt" "$tree/boost/"
cp -R "$BOOST/tools/build"/{bootstrap.sh,LICENSE.txt,src} "$tree/boost/tools/build/"
cp README.md test.sh qualify.py "$tree/webcpp/LICENSE_1_0.txt" "$kit/"
(cd "$tree" && tar --exclude='*/engine/b2' --exclude='*/engine/b2.exe' \
    -czf "$kit/sources.tar.gz" boost webcpp reference)
(cd "$kit" && shasum -a 256 sources.tar.gz > sources.sha256)
(cd "$work" && python3 -m zipfile -c WebCPP-Bencode-Mac.zip WebCPP-Bencode-Mac)
echo "$work/WebCPP-Bencode-Mac.zip"
```

The archive digest identifies the files in each package. Timestamps may
differ between builds. The inner source manifest verifies the same Bencode
headers, tests and examples for every build. A Linux run of the shared
Python driver checks the packaging and native tests only. Apple Clang
qualification still requires a successful run of `test.sh` on macOS.
