// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_OPTIMIZE_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_OPTIMIZE_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/compiler/enum_table.hpp>
#include <webcpp/json_schema/detail/compiler/opcode.hpp>
#include <webcpp/json_schema/detail/compiler/plan.hpp>
#include <webcpp/json_schema/detail/memory/resource.hpp>
#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/traits.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory_resource>
#include <span>

namespace webcpp::json_schema::detail {

/**
 Optimizes a plan as lowered, whose two lists of blocks are one.

 An optimization that changes nothing a run records is made in the instructions both lists share:
 an `enum` of @ref hashed_enum_size values or more is looked up by its hash.

 @tparam Traits The traits of the document and the plan.
*/
template <traits Traits>
class optimizer {
public:
    /** The allocator of the plan and of the scratch. */
    using allocator_type = Traits::allocator_type;

    /**
     An optimizer of `compiled`, lowered from `document`.

     @param document The document; it must outlive the optimizer.
     @param compiled The plan, changed in place; it must outlive the optimizer.
     @param allocator The allocator of the scratch.
    */
    optimizer(const ir::basic_document<Traits>& document, plan<Traits>& compiled,
              allocator_type allocator)
        : document_(document), plan_(compiled), resource_(allocator) {}

    /** Optimizes the plan. */
    void run() {
        for (instruction& in : plan_.code) {
            if (in.op == opcode::assert_enum && in.b >= hashed_enum_size) {
                hash_enum(in);
            }
        }
    }

private:
    /** Whether `added` more operands fit: an optimization that does not fit is not made. */
    [[nodiscard]] bool fit(std::uint64_t added) const noexcept {
        const std::uint64_t most = std::min<std::uint64_t>(0xFFFF'FFFFU, plan_.operands.max_size());
        return added <= most && plan_.operands.size() <= most - added;
    }

    /** Makes the `assert_enum` `in` an `assert_enum_hash`. */
    void hash_enum(instruction& in) {
        const std::uint64_t words = enum_table_size(in.b);
        if (!fit(words)) {
            return;
        }
        const auto at = static_cast<std::uint32_t>(plan_.operands.size());
        plan_.operands.resize(at + static_cast<std::size_t>(words));
        const std::span<std::uint32_t> operands(plan_.operands);
        fill_enum_table(
            operands.subspan(at), in.a, operands.subspan(in.a, in.b),
            [&](std::uint32_t id) -> const boost::json::value& {
                return document_.value(ir::value_id{id});
            },
            resource_.get());
        in.op = opcode::assert_enum_hash;
        in.a = at;
    }

    const ir::basic_document<Traits>& document_;
    plan<Traits>& plan_;
    resource_of<allocator_type> resource_;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_COMPILER_OPTIMIZE_HPP
