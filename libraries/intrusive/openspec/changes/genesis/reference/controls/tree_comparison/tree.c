// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <bearssl_hash.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <string.h>
#include "client.h"

// Match the Linux link check of the pinned BearSSL build.
extern const char webcpp_hash_bearssl_f8a2f3d_getentropy__add_third_party_bearssl_to_your_link;

static void wipe(br_sha256_context* state) {
    volatile unsigned char* bytes = (volatile unsigned char*)state;
    for (size_t i = 0; i < sizeof(*state); ++i)
        bytes[i] = 0;
    atomic_signal_fence(memory_order_seq_cst);
#ifdef WEBCPP_TEST_TREE_AUDIT
    record_wipe(state, sizeof(*state));
#endif
}

static void digest(const unsigned char* first, const unsigned char* second, unsigned char* out) {
    br_sha256_context initial = {0};
    const volatile char* link_check =
        &webcpp_hash_bearssl_f8a2f3d_getentropy__add_third_party_bearssl_to_your_link;
    char value = *link_check;
    (void)value;
    br_sha256_init(&initial);
    br_sha256_context active = initial;
    wipe(&initial);
    br_sha256_update(&active, first, 32);
    if (second)
        br_sha256_update(&active, second, 32);
    br_sha256_out(&active, out);
    wipe(&active);
}

typedef struct {
    unsigned char hash[32];
    bool mutated;
} node;

static node join(const node* left, const node* right, bool artificial) {
    node parent = {0};
    parent.mutated = left->mutated || right->mutated ||
                     (!artificial && memcmp(left->hash, right->hash, 32) == 0);
    unsigned char first_pass[32];
    digest(left->hash, right->hash, first_pass);
    digest(first_pass, NULL, parent.hash);
    return parent;
}

typedef struct {
    node values[tree_levels];
    bool occupied[tree_levels];
    size_t count;
} tree_state;

static bool append(tree_state* tree, node right) {
    if (tree->count >= (1u << tree_levels) - 1)
        return false;
    size_t level = 0;
    while (level < tree_levels && tree->occupied[level]) {
        right = join(&tree->values[level], &right, false);
        ++level;
    }
    if (level == tree_levels)
        return false;
    for (size_t i = 0; i < level; ++i)
        tree->occupied[i] = false;
    tree->values[level] = right;
    tree->occupied[level] = true;
    ++tree->count;
    return true;
}

// Fold a snapshot of the peaks. Never modify their slots during a read.
static node root(const tree_state* tree, size_t* peaks) {
    node result = {0};
    size_t height = 0;
    *peaks = 0;
    for (size_t level = 0; level < tree_levels; ++level) {
        if (!tree->occupied[level])
            continue;
        if (*peaks == 0) {
            result = tree->values[level];
            height = level;
        } else {
            while (height < level) {
                result = join(&result, &result, true);
                ++height;
            }
            result = join(&tree->values[level], &result, false);
            ++height;
        }
        ++*peaks;
    }
    return result;
}

int evaluate(const txid* identifiers, size_t count, prefix_result* results) {
    tree_state tree = {0};
    for (size_t i = 0; i < count; ++i) {
        node leaf = {0};
        memcpy(leaf.hash, identifiers[i].bytes, txid_size);
        WEBCPP_TEST_STEP("append");
        if (!append(&tree, leaf))
            return 2;
        WEBCPP_TEST_STEP("root");
        size_t peaks;
        node result = root(&tree, &peaks);
        memcpy(results[i].root.bytes, result.hash, txid_size);
        results[i].mutated = result.mutated;
        results[i].peaks = peaks;
        results[i].count = tree.count;
    }
    return 0;
}
