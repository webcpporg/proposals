#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

set -euo pipefail
for seed in 193 311 572 919 2301; do
    for b in gcc-o2 clang-o3 gcc-o3 clang-o2; do
        echo "$b $seed"
        taskset -c "${CPU:-2}" "$S/$b/study" "$LT/test/test_torrents" "$seed" > "$D/data/$b/$seed.csv"
    done
done
