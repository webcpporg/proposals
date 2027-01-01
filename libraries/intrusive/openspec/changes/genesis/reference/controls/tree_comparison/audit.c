// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <bearssl_hash.h>
#include <stdio.h>
#include <stdlib.h>
#include "client.h"

void record_step(const char* name) {
    puts(name);
}

static void capture(const char* kind, const void* address, size_t length) {
    const unsigned char* data = address;
    printf("%s ", kind);
    for (size_t i = 0; i < length; ++i)
        printf("%02x", (unsigned)data[i]);
    putchar('\n');
}

void record_wipe(const void* ptr, size_t length) {
    const unsigned char* data = ptr;
    if (length != sizeof(br_sha256_context))
        abort();
    for (size_t i = 0; i < length; ++i)
        if (data[i] != 0)
            abort();
    printf("wipe %zu\n", length);
}

void __real_br_sha256_init(br_sha256_context*);
void __real_br_sha224_update(br_sha224_context*, const void*, size_t);
void __real_br_sha256_out(const br_sha256_context*, void*);

void __wrap_br_sha256_init(br_sha256_context* state) {
    puts("init");
    __real_br_sha256_init(state);
}

void __wrap_br_sha224_update(br_sha224_context* state, const void* data, size_t length) {
    if (length != 32)
        abort();
    capture("update", data, length);
    __real_br_sha224_update(state, data, length);
}

void __wrap_br_sha256_out(const br_sha256_context* state, void* data) {
    __real_br_sha256_out(state, data);
    capture("out", data, 32);
}
