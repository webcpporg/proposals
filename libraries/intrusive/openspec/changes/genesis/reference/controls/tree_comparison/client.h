// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_TEST_TREE_CLIENT_H
#define WEBCPP_TEST_TREE_CLIENT_H

#include <stddef.h>

enum { tree_levels = 4, leaf_limit = 15, txid_size = 32 };

typedef struct {
    unsigned char bytes[txid_size];
} txid;

typedef struct {
    txid root;
    int mutated;
    size_t peaks;
    size_t count;
} prefix_result;

#ifdef __cplusplus
extern "C" {
#endif

// The caller supplies at most leaf_limit + 1 IDs and leaf_limit non-overlapping outputs.
// Return zero on success or 2 for insufficient capacity. The first fifteen results remain.
int evaluate(const txid* identifiers, size_t count, prefix_result* results);

#ifdef WEBCPP_TEST_TREE_AUDIT
void record_wipe(const void* ptr, size_t length);
void record_step(const char* name);
#define WEBCPP_TEST_STEP(name) record_step(name)
#else
#define WEBCPP_TEST_STEP(name) ((void)0)
#endif

#ifdef __cplusplus
}
#endif

#endif
