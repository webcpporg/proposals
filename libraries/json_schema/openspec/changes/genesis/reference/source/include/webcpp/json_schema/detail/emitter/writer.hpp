// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The writer of the emitter: a graph of the IR, planned by @ref reach_plan, written as a JSON value
 in the forms of 2020-12.

 The writer keeps its own stack of the nodes still to write, each with the slot of the output
 that is to hold it, so that a graph of any depth is written in the heap and not on the stack.
 A node's object is built whole, its subschemas left as placeholders; once the object is in its
 slot, the slots of those placeholders are found in it and queued.

 @see "The emitter", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_EMITTER_WRITER_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_EMITTER_WRITER_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/emitter/reach.hpp>
#include <webcpp/json_schema/detail/json/deep_copy.hpp>
#include <webcpp/json_schema/detail/numbers/compare.hpp>
#include <webcpp/json_schema/detail/numbers/decompose.hpp>
#include <webcpp/json_schema/errors.hpp>
#include <webcpp/json_schema/ir/document.hpp>
#include <webcpp/json_schema/ir/ids.hpp>
#include <webcpp/json_schema/ir/keyword.hpp>
#include <webcpp/json_schema/ir/node.hpp>
#include <webcpp/json_schema/numbers/number.hpp>
#include <webcpp/json_schema/traits.hpp>

#include <boost/json/array.hpp>
#include <boost/json/object.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/storage_ptr.hpp>
#include <boost/json/string.hpp>
#include <boost/json/value.hpp>
#include <boost/system/error_code.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory_resource>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace webcpp::json_schema::detail {

/** What the writer is asked: the part of the emit options it reads. */
struct writer_options {
    /** Whether a keyword 2020-12 cannot say is left out, and named, and not an error. */
    bool drop = false;

    /** Whether the root says which dialect it is in. */
    bool write_schema = true;

    /** The storage of the output. */
    boost::json::storage_ptr storage;
};

/** The value of a type's name, and the bit of the set it is. */
struct type_name {
    /** The bit. */
    std::uint8_t bit = 0;

    /** The name. */
    std::string_view name;
};

/** The seven types, in the order of their bits. */
inline constexpr auto type_names = std::to_array<type_name>({
    {.bit = ir::type_set::null, .name = "null"},
    {.bit = ir::type_set::boolean, .name = "boolean"},
    {.bit = ir::type_set::object, .name = "object"},
    {.bit = ir::type_set::array, .name = "array"},
    {.bit = ir::type_set::number, .name = "number"},
    {.bit = ir::type_set::string, .name = "string"},
    {.bit = ir::type_set::integer, .name = "integer"},
});

/**
 The bit of a type's name.

 @param name The name.
 @return The bit, or 0 for a name that is none of the seven.
*/
[[nodiscard]] constexpr std::uint8_t type_bit(std::string_view name) noexcept {
    for (const type_name& t : type_names) {
        if (t.name == name) {
            return t.bit;
        }
    }
    return 0;
}

/**
 The set of types a `type` value names.

 @param v The value.
 @return The bits, or nothing when it is neither a name nor an array of names of types.
*/
[[nodiscard]] inline std::optional<std::uint8_t> type_bits(const boost::json::value& v) noexcept {
    if (const auto* s = v.if_string()) {
        const std::uint8_t bit = type_bit(*s);
        return bit == 0 ? std::nullopt : std::optional(bit);
    }
    const auto* a = v.if_array();
    if (a == nullptr) {
        return std::nullopt;
    }
    std::uint8_t bits = 0;
    for (const boost::json::value& item : *a) {
        const auto* name = item.if_string();
        const std::uint8_t bit = name == nullptr ? 0 : type_bit(*name);
        if (bit == 0) {
            return std::nullopt;
        }
        bits = static_cast<std::uint8_t>(bits | bit);
    }
    return bits;
}

/**
 The writer of one graph.

 @tparam Traits The document's traits.
*/
template <traits Traits>
class writer {
public:
    /** The document written. */
    using document = ir::basic_document<Traits>;

    /**
     A writer of the graph `plan` describes.

     @param doc The document, which the writer does not outlive.
     @param plan The analysis of the graph, the same document's.
     @param options What is asked.
     @param scratch The resource every table of the writer allocates through.
     @throws std::bad_alloc When `scratch` throws it; without exceptions, the program ends.
    */
    writer(const document& doc, const reach_plan<Traits>& plan, const writer_options& options,
           std::pmr::memory_resource& scratch)
        : doc_(doc),
          plan_(plan),
          options_(options),
          storage_(options.storage),
          scratch_(&scratch),
          placed_(doc.size(), 0, &scratch),
          anchors_(&scratch),
          stack_(&scratch),
          children_(&scratch),
          names_(&scratch),
          obj_(options.storage),
          dropped_(options.storage) {
        index_anchors();
    }

    /**
     Writes the graph.

     @return The schema, or `errc::unrepresentable` at the node and the keyword the target
     cannot say, when nothing may be dropped.
     @throws std::bad_alloc When an allocator throws it; without exceptions, the program ends.
    */
    [[nodiscard]] result<boost::json::value> run() {
        boost::json::value out(storage_);
        const ir::node_id root = plan_.root();
        placed_[static_cast<std::size_t>(root)] = 1;
        if (is_boolean(root) && id_of(root).empty()) {
            out = doc_.at(root).kind == ir::node_kind::always_valid;
            return out;
        }
        stack_.push_back({.slot = &out, .node = root});
        while (!stack_.empty()) {
            const task t = stack_.back();
            stack_.pop_back();
            if (const auto r = write(t); !r) {
                return r.error();
            }
        }
        return out;
    }

private:
    // Where a node is to be written, and which node.
    struct task {
        boost::json::value* slot = nullptr;
        ir::node_id node{};
    };

    // A subschema of the object being built, to find again once the object is in its slot.
    struct child {
        std::string_view key;
        token_form form = token_form::none;
        std::string_view member;
        std::uint32_t index = 0;
        ir::node_id node{};
    };

    [[nodiscard]] static child child_of(std::string_view key, ir::node_id node) noexcept {
        return {
            .key = key,
            .form = token_form::none,
            .member = {},
            .index = 0,
            .node = node,
        };
    }

    [[nodiscard]] static child element_of(std::string_view key, std::uint32_t index,
                                          ir::node_id node) noexcept {
        return {
            .key = key,
            .form = token_form::element,
            .member = {},
            .index = index,
            .node = node,
        };
    }

    [[nodiscard]] static child member_of(std::string_view key, std::string_view member,
                                         ir::node_id node) noexcept {
        return {
            .key = key,
            .form = token_form::member,
            .member = member,
            .index = 0,
            .node = node,
        };
    }

    // The edge a subschema is written for: whether it is an entry of `$defs`, and its name.
    struct arrival {
        bool in_defs = false;
        ir::string_id member{};
    };

    void index_anchors() {
        const std::span<const ir::anchor> all = doc_.anchors();
        anchors_.resize(all.size());
        for (std::size_t i = 0; i < all.size(); ++i) {
            anchors_[i] = static_cast<std::uint32_t>(i);
        }
        std::ranges::stable_sort(anchors_, {}, [&all](std::uint32_t i) { return all[i].target; });
    }

    [[nodiscard]] bool is_boolean(ir::node_id n) const noexcept {
        return doc_.at(n).kind != ir::node_kind::object;
    }

    // The `$id` of a node: the URI of the resource it is the root of, unless it is the default.
    [[nodiscard]] std::string_view id_of(ir::node_id n) const {
        const ir::resource_id r = doc_.at(n).resource;
        const ir::resource& res = doc_.resources()[static_cast<std::size_t>(r)];
        if (res.root != n || (r == plan_.root_resource() && n != plan_.root())) {
            return {};
        }
        const std::string_view uri = doc_.string(res.uri);
        return uri == default_base_uri ? std::string_view() : uri;
    }

    [[nodiscard]] std::string_view name_of(const ir::keyword& kw) const {
        const std::string_view canonical = keyword_name(kw.kind);
        return canonical.empty() ? doc_.string(kw.name) : canonical;
    }

    // The URI fragment, or the URI and fragment, that refers to `target` from the current node.
    [[nodiscard]] std::pmr::string address(ir::node_id target) const {
        std::pmr::string within(scratch_);
        plan_.write_pointer(target, false, true, within);
        std::pmr::string out(scratch_);
        const ir::resource_id there = doc_.at(target).resource;
        if (there != doc_.at(node_).resource) {
            out += doc_.string(doc_.resources()[static_cast<std::size_t>(there)].uri);
        }
        if (there == doc_.at(node_).resource || !within.empty()) {
            out += '#';
            out += within;
        }
        return out;
    }

    [[nodiscard]] boost::json::value reference_value(ir::node_id target) const {
        boost::json::value v(storage_);
        v.emplace_object().emplace("$ref", boost::json::string(address(target), storage_));
        return v;
    }

    // The value of a subschema at one edge: whole when that edge is where it is written, else
    // the reference to where it is. `task` tells the caller the value is yet to be written.
    [[nodiscard]] boost::json::value child_value(ir::node_id target, const arrival& edge,
                                                 bool& task) {
        task = false;
        const node_plan& p = plan_.of(target);
        const bool home = p.defs_owner == ir::no_node ||
                          (edge.in_defs && p.defs_owner == node_ && p.defs_name == edge.member);
        if (p.extracted || !home) {
            return reference_value(target);
        }
        if (is_boolean(target) && id_of(target).empty()) {
            return doc_.at(target).kind == ir::node_kind::always_valid;
        }
        unsigned char& placed = placed_[static_cast<std::size_t>(target)];
        if (placed != 0) {
            return reference_value(target);
        }
        placed = 1;
        task = true;
        return boost::json::value(storage_);
    }

    [[nodiscard]] boost::json::value copy(const boost::json::value& v) const {
        return deep_copy(v, storage_, *scratch_);
    }

    // The keyword the target cannot say: an error, or a name in `x-webcpp-dropped`.
    [[nodiscard]] result<void> refuse(std::string_view what) {
        if (options_.drop) {
            dropped_.emplace_back(boost::json::string(what, storage_));
            return {};
        }
        std::pmr::string where(scratch_);
        plan_.write_pointer(node_, true, false, where);
        return make_diagnostic(errc::unrepresentable, where, what);
    }

    // One node: its object, then the slots of the subschemas it holds.
    [[nodiscard]] result<void> write(const task& t) {
        node_ = t.node;
        obj_ = boost::json::object(storage_);
        dropped_ = boost::json::array(storage_);
        children_.clear();
        defs_written_ = false;
        const std::span<const ir::keyword> keywords = doc_.keywords(node_);
        obj_.reserve(keywords.size() + 6);
        if (auto r = write_preamble(); !r) {
            return r;
        }
        if (is_boolean(node_)) {
            if (doc_.at(node_).kind == ir::node_kind::never_valid) {
                obj_.emplace("not", boost::json::object(storage_));
            }
        }
        for (const ir::keyword& kw : keywords) {
            if (auto r = write_keyword(kw); !r) {
                return r;
            }
        }
        if (auto r = write_defs(); !r) {
            return r;
        }
        if (!dropped_.empty()) {
            obj_.emplace("x-webcpp-dropped", std::move(dropped_));
        }
        *t.slot = std::move(obj_);
        queue_children(*t.slot);
        return {};
    }

    void queue_children(boost::json::value& slot) {
        boost::json::object& obj = slot.get_object();
        for (const child& c : children_) {
            boost::json::value* v = &obj.find(c.key)->value();
            if (c.form == token_form::member) {
                v = &v->get_object().find(c.member)->value();
            } else if (c.form == token_form::element) {
                v = &v->get_array()[c.index];
            }
            stack_.push_back({.slot = v, .node = c.node});
        }
    }

    [[nodiscard]] result<void> write_preamble() {
        if (node_ == plan_.root() && options_.write_schema) {
            obj_.emplace("$schema", "https://json-schema.org/draft/2020-12/schema");
        }
        if (const std::string_view id = id_of(node_); !id.empty()) {
            obj_.emplace("$id", boost::json::string(id, storage_));
        }
        return write_anchors();
    }

    // The name of an anchor in its slot, once; a second, or one with no name, is refused.
    [[nodiscard]] result<void> note_anchor(std::optional<std::string_view>& slot,
                                           std::string_view name, std::string_view keyword) {
        if (slot || name.empty()) {
            return refuse(keyword);
        }
        slot = name;
        return {};
    }

    // `$anchor`, then `$dynamicAnchor`: a node can say each once. A `$dynamicAnchor` is also
    // an anchor of its own name, which the document holds twice and the output says once.
    [[nodiscard]] result<void> write_anchors() {
        const std::span<const ir::anchor> all = doc_.anchors();
        const auto key = [&all](std::uint32_t i) { return all[i].target; };
        const auto [first, last] = std::ranges::equal_range(anchors_, node_, {}, key);
        std::optional<std::string_view> dynamic;
        std::optional<std::string_view> plain;
        for (const bool want_dynamic : {true, false}) {
            for (auto it = first; it != last; ++it) {
                const ir::anchor& a = all[*it];
                const std::string_view name = doc_.string(a.name);
                if (a.dynamic != want_dynamic || (!want_dynamic && dynamic == name)) {
                    continue;
                }
                const auto r = want_dynamic ? note_anchor(dynamic, name, "$dynamicAnchor")
                                            : note_anchor(plain, name, "$anchor");
                if (!r) {
                    return r;
                }
            }
        }
        if (plain) {
            obj_.emplace("$anchor", boost::json::string(*plain, storage_));
        }
        if (dynamic) {
            obj_.emplace("$dynamicAnchor", boost::json::string(*dynamic, storage_));
        }
        return {};
    }

    [[nodiscard]] result<void> write_keyword(const ir::keyword& kw) {
        if (kw.kind == ir::keyword_kind::ignored) {
            return {};
        }
        if (kw.kind == ir::keyword_kind::defs) {
            return write_defs();
        }
        return std::visit([&](const auto& payload) { return write_payload(kw, payload); }, kw.data);
    }

    [[nodiscard]] static result<void> write_payload([[maybe_unused]] const ir::keyword& kw,
                                                    [[maybe_unused]] std::monostate payload) {
        return {};
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::subschema& s) {
        add_single(name_of(kw), s.schema);
        return {};
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::contains_payload& c) {
        add_single(name_of(kw), c.schema);
        return {};
    }

    void add_single(std::string_view key, ir::node_id target) {
        bool task = false;
        boost::json::value v = child_value(target, {}, task);
        obj_.emplace(key, std::move(v));
        if (task) {
            children_.push_back(child_of(key, target));
        }
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::subschema_list& l) {
        const std::string_view key = name_of(kw);
        const std::span<const ir::node_id> nodes = doc_.nodes(l.nodes);
        boost::json::array items(storage_);
        items.reserve(nodes.size());
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            bool task = false;
            items.push_back(child_value(nodes[i], {}, task));
            if (task) {
                children_.push_back(element_of(key, static_cast<std::uint32_t>(i), nodes[i]));
            }
        }
        obj_.emplace(key, std::move(items));
        return {};
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::named_subschemas& m) {
        const std::string_view key = name_of(kw);
        boost::json::object members(storage_);
        for (const ir::named_subschema& e : doc_.entries(m.entries)) {
            add_member(members, key, e, false);
        }
        obj_.emplace(key, std::move(members));
        return {};
    }

    void add_member(boost::json::object& into, std::string_view key, const ir::named_subschema& e,
                    bool in_defs) {
        const std::string_view name = doc_.string(e.name);
        if (into.contains(name)) {
            return;
        }
        bool task = false;
        boost::json::value v = child_value(e.schema, {.in_defs = in_defs, .member = e.name}, task);
        into.emplace(name, std::move(v));
        if (task) {
            children_.push_back(member_of(key, name, e.schema));
        }
    }

    // `$defs`: the entries of every `defs` keyword the node has, then the nodes extracted into
    // it, then, at the output's root, the resources embedded.
    [[nodiscard]] result<void> write_defs() {
        if (defs_written_) {
            return {};
        }
        defs_written_ = true;
        boost::json::object defs(storage_);
        for (const ir::keyword& kw : doc_.keywords(node_)) {
            const auto* m = std::get_if<ir::named_subschemas>(&kw.data);
            if (kw.kind != ir::keyword_kind::defs || m == nullptr) {
                continue;
            }
            for (const ir::named_subschema& e : doc_.entries(m->entries)) {
                add_member(defs, "$defs", e, true);
            }
        }
        for (ir::node_id n = plan_.of(node_).first_definition; n != ir::no_node;
             n = plan_.of(n).next_definition) {
            add_definition(defs, "__schema", plan_.of(n).number, n);
        }
        if (node_ == plan_.root()) {
            for (const ir::node_id n : plan_.embedded()) {
                add_definition(defs, "__resource", plan_.of(n).resource_number, n);
            }
        }
        if (!defs.empty()) {
            obj_.emplace("$defs", std::move(defs));
        }
        return {};
    }

    void add_definition(boost::json::object& defs, std::string_view stem, std::uint32_t number,
                        ir::node_id target) {
        std::pmr::string& name = names_.emplace_back();
        name += stem;
        name += std::to_string(number);
        defs.emplace(name, boost::json::value(storage_));
        placed_[static_cast<std::size_t>(target)] = 1;
        children_.push_back(member_of("$defs", name, target));
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::reference& r) {
        if (r.target == ir::no_node) {
            return refuse(name_of(kw));
        }
        obj_.emplace(name_of(kw), boost::json::string(address(r.target), storage_));
        return {};
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw,
                                             const ir::dynamic_reference& r) {
        if (r.form != ir::dynamic_form::dynamic) {
            return refuse(name_of(kw));
        }
        obj_.emplace(name_of(kw), boost::json::string(doc_.string(r.uri), storage_));
        return {};
    }

    [[nodiscard]] boost::json::value types_value(const ir::keyword& kw, ir::type_set set) const {
        if (kw.source != ir::no_value) {
            const boost::json::value& written = doc_.value(kw.source);
            if (type_bits(written) == set.bits) {
                return copy(written);
            }
        }
        const std::uint8_t bits = set.bits;
        if (std::popcount(static_cast<unsigned>(bits)) == 1) {
            for (const type_name& t : type_names) {
                if (t.bit == bits) {
                    return boost::json::string(t.name, storage_);
                }
            }
        }
        boost::json::array names(storage_);
        for (const type_name& t : type_names) {
            if ((bits & t.bit) != 0) {
                names.emplace_back(boost::json::string(t.name, storage_));
            }
        }
        return names;
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::types& t) {
        if (!t.integer_by_value) {
            return refuse(name_of(kw));
        }
        obj_.emplace(name_of(kw), types_value(kw, t.set));
        return {};
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::constant& c) {
        obj_.emplace(name_of(kw), copy(doc_.value(c.value)));
        return {};
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::constants& c) {
        boost::json::array items(storage_);
        for (const ir::value_id v : doc_.values(c.values)) {
            items.push_back(copy(doc_.value(v)));
        }
        obj_.emplace(name_of(kw), std::move(items));
        return {};
    }

    // A number as JSON writes it: an integer as it is, anything else only when the double of its
    // shortest text is the number itself.
    [[nodiscard]] std::optional<boost::json::value> number_value(
        const ir::number<typename Traits::number_type>& n) const {
        if (const auto* i = std::get_if<0>(&n)) {
            return boost::json::value(*i, storage_);
        }
        if (const auto* u = std::get_if<1>(&n)) {
            return boost::json::value(*u, storage_);
        }
        const auto& number = std::get<2>(n);
        std::array<char, 128> text{};
        const std::size_t length =
            number_traits<typename Traits::number_type>::to_chars(text, number);
        if (length == 0) {
            return std::nullopt;
        }
        boost::system::error_code ec;
        boost::json::value parsed =
            boost::json::parse(std::string_view(text.data(), length), ec, storage_);
        const std::optional<decomposed> back = ec ? std::nullopt : decompose_value(parsed);
        if (!back || compare(decompose(n), *back) != 0) {
            return std::nullopt;
        }
        return parsed;
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::bound& b) {
        std::optional<boost::json::value> v = number_value(doc_.number(b.value));
        if (!v) {
            return refuse(name_of(kw));
        }
        obj_.emplace(name_of(kw), std::move(*v));
        return {};
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::count& c) {
        obj_.emplace(name_of(kw), boost::json::value(c.value, storage_));
        return {};
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::text& t) {
        obj_.emplace(name_of(kw), boost::json::string(doc_.string(t.value), storage_));
        return {};
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::format_payload& f) {
        obj_.emplace(name_of(kw), boost::json::string(doc_.string(f.name), storage_));
        return {};
    }

    [[nodiscard]] boost::json::array strings_value(ir::range r) const {
        boost::json::array items(storage_);
        for (const ir::string_id s : doc_.strings(r)) {
            items.emplace_back(boost::json::string(doc_.string(s), storage_));
        }
        return items;
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::names& n) {
        obj_.emplace(name_of(kw), strings_value(n.strings));
        return {};
    }

    [[nodiscard]] result<void> write_payload(const ir::keyword& kw, const ir::dependencies& d) {
        boost::json::object entries(storage_);
        for (const ir::dependency& e : doc_.dependencies(d.entries)) {
            entries.emplace(doc_.string(e.name), strings_value(e.strings));
        }
        obj_.emplace(name_of(kw), std::move(entries));
        return {};
    }

    // A keyword of a user vocabulary is written as it was read, or not at all.
    [[nodiscard]] result<void> write_payload(const ir::keyword& kw,
                                             [[maybe_unused]] const ir::user_payload& payload) {
        if (kw.source == ir::no_value) {
            return refuse(name_of(kw));
        }
        obj_.emplace(name_of(kw), copy(doc_.value(kw.source)));
        return {};
    }

    const document& doc_;
    const reach_plan<Traits>& plan_;
    writer_options options_;
    boost::json::storage_ptr storage_;
    std::pmr::memory_resource* scratch_;
    std::pmr::vector<unsigned char> placed_;
    std::pmr::vector<std::uint32_t> anchors_;
    std::pmr::vector<task> stack_;
    std::pmr::vector<child> children_;
    std::pmr::deque<std::pmr::string> names_;
    boost::json::object obj_;
    boost::json::array dropped_;
    ir::node_id node_{};
    bool defs_written_ = false;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_EMITTER_WRITER_HPP
