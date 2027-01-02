// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/config.hpp>

#include <intrusive/examples/mssmt/tree.hpp>
#include <webcpp/intrusive/algorithm/sparse.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/sparse.hpp>

#include <boost/intrusive/options.hpp>

#include <array>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <vector>

namespace mssmt = webcpp::intrusive::examples::mssmt;

namespace {
using namespace mssmt;

// tag::select[]
struct asset_record {
    key address;
    sum value;
};

struct extract_key {
    using type = key;

    key operator()(asset_record const& record) const { return record.address; }
};

using columns = wi::sparse_soa<sum, std::uint16_t>;
using portfolio =
    wi::sparse_tree<sum, wi::sparse_empty<zero_table>, wi::sparse_parent<branch>,
                    boost::intrusive::key_of_value<extract_key>, wi::sparse_storage<columns>>;
// end::select[]

bool demonstrate(empty_chain const& table, bool version_one) {
    // tag::bind[]
    auto slots = wi::sparse_storage_size<256, std::uint16_t>(2);
    if (!slots) {
        return false;
    }
    std::vector<std::optional<sum>> values(*slots);
    std::vector<std::array<std::uint16_t, 2>> links(*slots);
    columns storage{values, links};
    zero_table const empty{&table};
    branch const parent{.values = &table, .version_one = version_one};
    portfolio assets{storage, empty, parent};
    std::vector<portfolio::frame_type> work(portfolio::workspace_size);
    if (!assets.status()) {
        return false;
    }
    // end::bind[]
    // tag::insert[]
    auto left = leaf("left", 3);
    auto right = leaf("right", 5);
    if (!left || !right) {
        return false;
    }
    asset_record const first{.address = {}, .value = *left};
    asset_record const second{.address = {1}, .value = *right};
    if (!assets.insert_or_assign(first, &asset_record::value, work) ||
        !assets.insert_or_assign(second, &asset_record::value, work)) {
        return false;
    }
    auto root = assets.root();
    if (!root || root->total != 8) {
        return false;
    }
    // end::insert[]
    // tag::proof[]
    wi::lsb_path<256> const bits;
    proof path{};
    key const missing{2};
    if (!(assets.prove(first.address, path) == true) ||
        !(wi::verify_sparse_inclusion<256>(*root, first.address, first.value, path, bits, empty,
                                           parent) == true)) {
        return false;
    }
    if (!(assets.prove(missing, path) == false) ||
        !(wi::verify_sparse_absence<256>(*root, missing, path, bits, empty, parent) == true)) {
        return false;
    }
    auto excessive = leaf("left", UINT64_MAX);
    if (!excessive ||
        assets.insert_or_assign(first.address, *excessive, work).error() != wi::error::overflow ||
        !(assets.root() == *root)) {
        return false;
    }
    // end::proof[]
    std::printf("V%d sum %llu, inclusion and absence verified, overflow rejected\n%s\n",
                version_one ? 1 : 0, static_cast<unsigned long long>(root->total),
                hex(*root).c_str());
    return true;
}

int run_example() {
    mssmt::empty_chain table{};
    return mssmt::fill(table) && demonstrate(table, false) && demonstrate(table, true) ? 0 : 1;
}
}  // namespace

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        return run_example();
    } catch (...) {
        return 2;
    }
#else
    return run_example();
#endif
}
