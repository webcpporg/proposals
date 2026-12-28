# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

# json_schema's Bowtie harness, bowtie_webcpp.cpp, as a container: built from the context run.sh
# stages, this directory's program and the headers it includes, with Boost from its own release,
# whose checksum the superproject pins (tools/ci/actions/boost/install.sh). The base image is
# pinned by the digest of its index.
FROM alpine:3.23@sha256:5dda816445facf5f7282dc7689a333278834c74265ba25db2e2eb90509e3a9dd AS build
RUN apk add --no-cache curl g++
ARG BOOST_SHA256
RUN curl -fsSL -o /boost.tar.gz \
      https://archives.boost.io/release/1.92.0/source/boost_1_92_0.tar.gz \
    && echo "${BOOST_SHA256}  /boost.tar.gz" | sha256sum -c - \
    && tar -xzf /boost.tar.gz && mv /boost_1_92_0 /boost
COPY . /context
WORKDIR /context
# The macros are webcpp's one configuration of Boost.Regex (the Jamroot's boost_regex).
RUN g++ -std=c++20 -O2 -DNDEBUG -DBOOST_REGEX_MAX_BLOCKS=1024 -DBOOST_REGEX_MAX_CACHE_BLOCKS=16 \
      -Iinclude -isystem /boost bowtie_webcpp.cpp boost_json.cpp \
      /boost/libs/charconv/src/*.cpp $(find /boost/libs/url/src -name '*.cpp') -o /bowtie_webcpp

FROM alpine:3.23@sha256:5dda816445facf5f7282dc7689a333278834c74265ba25db2e2eb90509e3a9dd
RUN apk add --no-cache libstdc++
COPY --from=build /bowtie_webcpp /usr/local/bin/bowtie_webcpp
CMD ["bowtie_webcpp"]
