# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Emit independent BEP 52 row anchors for the native timing control."""
import hashlib

for count in (1, 3, 17, 65537, 1000000):
    row = [i.to_bytes(32, "little") for i in range(1, count + 1)]
    row.extend([bytes(32)] * ((1 << (count - 1).bit_length()) - count))
    while len(row) > 1:
        row = [hashlib.sha256(row[i] + row[i + 1]).digest() for i in range(0, len(row), 2)]
    print(count, row[0].hex())
