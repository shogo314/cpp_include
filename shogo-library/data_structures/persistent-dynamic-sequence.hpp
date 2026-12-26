#pragma once

/**
 * @file persistent-dynamic-sequence.hpp
 * @brief 永続列
 */

#include <algorithm>
#include <cassert>
#include <limits>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "internal/persistent_dynamic_sequence.hpp"
// https://github.com/shogo314/shogo-library/blob/6842d834f471004524292699c514e254ca138c04/src/data_structures/persistent-dynamic-sequence.hpp

/**
 * @brief 途中への挿入・削除や区間の取り出しができる永続列
 * @tparam T 要素の型
 */
template <typename T>
class PersistentDynamicSequence {
    struct Node;
    using Ptr = std::shared_ptr<const Node>;

    struct Node {
        Ptr left, right;
        std::optional<T> value;
        long long size;
        int height;
        bool reversed = false;

        explicit Node(const T& x) : value(x), size(1), height(1) {}
        Node(const Ptr& l, const Ptr& r, bool reversed = false) : left(l), right(r), size(l->size + r->size), height(1 + std::max(l->height, r->height)), reversed(reversed) {}
    };

    Ptr root;

    explicit PersistentDynamicSequence(Ptr root) : root(std::move(root)) {}

    using Tree = internal_persistent_dynamic_sequence::Tree<Node, PersistentDynamicSequence>;
    friend Tree;

    static Ptr branch(const Ptr& left, const Ptr& right) { return std::make_shared<Node>(left, right); }
    static Ptr reversed_node(const Ptr& node) {
        if (node->size == 1) return node;
        return std::make_shared<Node>(node->left, node->right, !node->reversed);
    }
    static std::pair<Ptr, Ptr> children(const Ptr& node) {
        if (!node->reversed) return {node->left, node->right};
        return {reversed_node(node->right), reversed_node(node->left)};
    }

    static void append_values(const Node* node, bool reversed, std::vector<T>& result) {
        if (!node) return;
        if (node->value) {
            result.push_back(*node->value);
            return;
        }
        reversed ^= node->reversed;
        const auto [left, right] = internal_persistent_dynamic_sequence::ordered_children(*node, reversed);
        append_values(left.get(), reversed, result);
        append_values(right.get(), reversed, result);
    }

   public:
    using Split = internal_persistent_dynamic_sequence::Split<PersistentDynamicSequence>;

    PersistentDynamicSequence() = default;
    explicit PersistentDynamicSequence(const std::vector<T>& values) : root(Tree(*this).build(values, 0, static_cast<long long>(values.size()))) {}

    long long size() const { return root ? root->size : 0; }
    bool empty() const { return !root; }

    T get(long long k) const {
        assert(0 <= k && k < size());
        const Node* node = root.get();
        bool reversed = false;
        while (!node->value) {
            reversed ^= node->reversed;
            const auto [left, right] = internal_persistent_dynamic_sequence::ordered_children(*node, reversed);
            long long left_size = left->size;
            if (k < left_size) {
                node = left.get();
            } else {
                k -= left_size;
                node = right.get();
            }
        }
        return *node->value;
    }
    T operator[](long long k) const { return get(k); }
    T front() const { return get(0); }
    T back() const { return get(size() - 1); }

    PersistentDynamicSequence set(long long k, const T& x) const {
        assert(0 <= k && k < size());
        return PersistentDynamicSequence(Tree(*this).edit(root, k, std::make_shared<Node>(x), false));
    }

    PersistentDynamicSequence slice(long long l, long long r) const {
        assert(0 <= l && l <= r && r <= size());
        return PersistentDynamicSequence(Tree(*this).slice(root, l, r));
    }

    Split split(long long k) const {
        assert(0 <= k && k <= size());
        auto [left, right] = Tree(*this).split(root, k);
        return {PersistentDynamicSequence(std::move(left)), PersistentDynamicSequence(std::move(right))};
    }

    PersistentDynamicSequence reverse(long long l, long long r) const {
        assert(0 <= l && l <= r && r <= size());
        return PersistentDynamicSequence(Tree(*this).reverse(root, l, r));
    }

    PersistentDynamicSequence concat(const PersistentDynamicSequence& other) const {
        assert(other.size() <= std::numeric_limits<long long>::max() - size());
        return PersistentDynamicSequence(Tree(*this).join(root, other.root));
    }

    PersistentDynamicSequence insert(long long k, const T& x) const {
        assert(0 <= k && k <= size());
        assert(size() < std::numeric_limits<long long>::max());
        return PersistentDynamicSequence(Tree(*this).edit(root, k, std::make_shared<Node>(x), true));
    }
    PersistentDynamicSequence erase(long long k) const {
        assert(0 <= k && k < size());
        return PersistentDynamicSequence(Tree(*this).edit(root, k, nullptr, false));
    }
    PersistentDynamicSequence push_front(const T& x) const { return insert(0, x); }
    PersistentDynamicSequence push_back(const T& x) const { return insert(size(), x); }
    PersistentDynamicSequence pop_front() const { return erase(0); }
    PersistentDynamicSequence pop_back() const { return erase(size() - 1); }

    std::vector<T> to_vector() const {
        std::vector<T> result;
        result.reserve(size());
        append_values(root.get(), false, result);
        return result;
    }
};
