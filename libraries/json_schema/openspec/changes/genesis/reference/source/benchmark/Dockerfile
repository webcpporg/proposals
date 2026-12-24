# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

# The three programs run.py times in containers, one stage each: the benchmark's own programs for
# Blaze and ajv, and json_schema's runner, compiled by Blaze's compiler with the options for speed
# that the benchmark and Blaze's own build give it. The context is the one run.py stages: blaze/
# and ajv/ from the clone of the benchmark, which no file of this repository copies, and
# json_schema/ from this checkout. Every base image is pinned by the digest of its index; the
# benchmark's own files take the newest compiler and the newest Blaze, which would measure
# something else each day.
FROM docker.io/library/gcc:16.2.0@sha256:e2338072078aed0635b9e06de17d9fe2692adbd6d86515523e9f7cb635dc2e34 AS compiler

FROM compiler AS blaze
RUN apt-get update && apt-get install -y --no-install-recommends cmake \
    && rm -rf /var/lib/apt/lists/*
ARG BLAZE_COMMIT
RUN git init -q /app/repo && cd /app/repo \
    && git fetch -q --depth 1 https://github.com/sourcemeta/blaze "${BLAZE_COMMIT}" \
    && git -c advice.detachedHead=false checkout -q FETCH_HEAD
COPY blaze /app
RUN cmake -S /app -B /app/build -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF \
    && cmake --build /app/build --parallel 4
ENTRYPOINT ["/app/build/blaze_benchmark"]

FROM docker.io/library/node:26.13.1-alpine3.24@sha256:6bd9ab43c0ec0190ca7b2d193906cb8b7edf6e7f4afa43ddeccd6452710bffb5 AS ajv
COPY ajv /app
RUN npm ci --ignore-scripts --prefix /app
ENTRYPOINT ["node", "--disable-warning=ExperimentalWarning", "/app/main.mjs"]

FROM compiler AS json_schema
ARG BOOST_SHA256
RUN curl -fsSL -o /boost.tar.gz \
      https://archives.boost.io/release/1.92.0/source/boost_1_92_0.tar.gz \
    && echo "${BOOST_SHA256}  /boost.tar.gz" | sha256sum -c - \
    && tar -xzf /boost.tar.gz && mv /boost_1_92_0 /boost && rm /boost.tar.gz
COPY json_schema /app
WORKDIR /app
# The macros are webcpp's one configuration of Boost.Regex (the Jamroot's boost_regex).
RUN g++ -std=c++20 -O3 -DNDEBUG -march=native -mtune=native -flto=auto -funroll-loops \
      -DBOOST_REGEX_MAX_BLOCKS=1024 -DBOOST_REGEX_MAX_CACHE_BLOCKS=16 \
      -Iinclude -isystem /boost runner.cpp boost_json.cpp \
      /boost/libs/charconv/src/*.cpp $(find /boost/libs/url/src -name '*.cpp') -o /app/runner
ENTRYPOINT ["/app/runner"]
