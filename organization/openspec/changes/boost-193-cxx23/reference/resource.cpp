// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <boost/config.hpp>
#include <boost/container/pmr/memory_resource.hpp>
#include <boost/json.hpp>
#include <boost/json/src.hpp>
#include <boost/version.hpp>

#include <cstddef>
#include <cstdio>
#include <cstdlib>

static_assert(BOOST_CXX_VERSION > 202002L);

namespace {

// Observe the upstream allocation through its public interface. This probe makes a single
// small allocation. Back it with fixed storage so an incorrect deallocation size is harmless.
class upstream final : public boost::container::pmr::memory_resource {
    unsigned char buffer_[4096]{};
    boost::json::static_resource pool_{buffer_};
    void* block_{};
    std::size_t bytes_{};
    std::size_t alignment_{};
    bool matched_{};

    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        if (block_ != nullptr)
            std::abort();
        block_ = pool_.allocate(bytes, alignment);
        bytes_ = bytes;
        alignment_ = alignment;
        return block_;
    }

    void do_deallocate(void* block, std::size_t bytes, std::size_t alignment) override {
        std::printf("BOOST_VERSION=%d allocated=%zu deallocated=%zu\n", BOOST_VERSION, bytes_,
                    bytes);
        matched_ = block == block_ && bytes == bytes_ && alignment == alignment_;
    }

    bool do_is_equal(memory_resource const& other) const noexcept override {
        return this == &other;
    }

public:
    bool matched() const noexcept { return matched_; }
};

}  // namespace

int main() {
    upstream audit;
    boost::json::monotonic_resource arena(1024, &audit);
    (void)arena.allocate(8);
    arena.release();
    if (!audit.matched())
        return 1;
    boost::system::error_code ec;
    auto const value = boost::json::parse("1.25", ec);
    if (ec || !value.is_double() || value.as_double() != 1.25)
        return 2;
    auto const decoded = boost::json::parse(boost::json::serialize(value), ec);
    return ec || decoded != value ? 3 : 0;
}
