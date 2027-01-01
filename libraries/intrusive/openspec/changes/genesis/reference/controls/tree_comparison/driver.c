// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Compile this translation unit separately with LTO disabled. Each timed
// iteration calls an opaque external function whose output the caller owns.
#define _POSIX_C_SOURCE 200809L
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "client.h"

static void report(const prefix_result* result) {
    printf("%zu %zu %d ", result->count, result->peaks, result->mutated);
    for (size_t i = 0; i < txid_size; ++i)
        printf("%02x", (unsigned)result->root.bytes[i]);
    putchar('\n');
}

#ifdef WEBCPP_TEST_TREE_TIMING
static uint64_t now(clockid_t source) {
    struct timespec timestamp;
    if (clock_gettime(source, &timestamp) != 0)
        abort();
    return (uint64_t)timestamp.tv_sec * UINT64_C(1000000000) + (uint64_t)timestamp.tv_nsec;
}

static int benchmark(const txid* leaves, size_t count, prefix_result* results) {
    prefix_result warmup[leaf_limit] = {0};
    if (count != leaf_limit || evaluate(leaves, count, warmup) != 0)
        return 6;
    int failed = 0;
    const uint64_t wall_start = now(CLOCK_MONOTONIC);
    const uint64_t cpu_start = now(CLOCK_PROCESS_CPUTIME_ID);
    for (size_t i = 0; i < WEBCPP_TEST_TREE_TIMING; ++i)
        failed |= evaluate(leaves, count, results);
    const uint64_t cpu = now(CLOCK_PROCESS_CPUTIME_ID) - cpu_start;
    const uint64_t wall = now(CLOCK_MONOTONIC) - wall_start;
    if (failed)
        return 7;
    for (size_t i = 0; i < count; ++i) {
        if (warmup[i].count != results[i].count || warmup[i].peaks != results[i].peaks ||
            warmup[i].mutated != results[i].mutated ||
            memcmp(warmup[i].root.bytes, results[i].root.bytes, txid_size) != 0)
            return 8;
    }
    printf("%" PRIu64 " %" PRIu64 "\n", wall, cpu);
    return 0;
}
#endif

int main(void) {
    txid leaves[leaf_limit + 1];
    prefix_result results[leaf_limit + 1] = {0};
    size_t count = 0;
    int incomplete = 0;
    while (count < leaf_limit + 1) {
        size_t used = fread(leaves[count].bytes, 1, txid_size, stdin);
        if (used != txid_size) {
            incomplete = used != 0 || !feof(stdin) || ferror(stdin);
            break;
        }
        ++count;
    }
    size_t guard = count < leaf_limit ? count : leaf_limit;
    memset(&results[guard], 0xA5, sizeof(results[guard]));
#ifdef WEBCPP_TEST_TREE_TIMING
    int status = benchmark(leaves, count, results);
#else
    int status = evaluate(leaves, count, results);
#endif
    const unsigned char* bytes = (const unsigned char*)&results[guard];
    for (size_t i = 0; i < sizeof(results[guard]); ++i)
        if (bytes[i] != 0xA5)
            return 9;
    for (size_t i = 0; i < count && i < leaf_limit; ++i)
        report(&results[i]);
    return status ? status : incomplete;
}
