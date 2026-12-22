#pragma once
// https://github.com/shogo314/shogo-library/blob/a39862662f5d404716e8c8985e5d395977a0b454/src/data_structures/persistent-dynamic-sequence.hpp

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

/**
 * @brief 両端を更新した新しい版を作れる列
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

        explicit Node(const T& x) : value(x), size(1), height(1) {}
        Node(const Ptr& l, const Ptr& r) : left(l), right(r), size(l->size + r->size), height(1 + std::max(l->height, r->height)) {}
    };

    Ptr root;

    explicit PersistentDynamicSequence(Ptr root) : root(std::move(root)) {}

    // 高さの差が最大 2 の隣り合う部分木を結合する。
    static Ptr balance(const Ptr& left, const Ptr& right) {
        if (!left) return right;
        if (!right) return left;
        if (left->height > right->height + 1) {
            const auto& a = left->left;
            const auto& b = left->right;
            if (a->height >= b->height) return std::make_shared<Node>(a, std::make_shared<Node>(b, right));
            return std::make_shared<Node>(std::make_shared<Node>(a, b->left), std::make_shared<Node>(b->right, right));
        }
        if (right->height > left->height + 1) {
            const auto& a = right->left;
            const auto& b = right->right;
            if (b->height >= a->height) return std::make_shared<Node>(std::make_shared<Node>(left, a), b);
            return std::make_shared<Node>(std::make_shared<Node>(left, a->left), std::make_shared<Node>(a->right, b));
        }
        return std::make_shared<Node>(left, right);
    }

    // 高い側を下り、左右の高さが揃うところで結合する。
    static Ptr join(const Ptr& left, const Ptr& right) {
        if (left->height > right->height + 1) return balance(left->left, join(left->right, right));
        if (right->height > left->height + 1) return balance(join(left, right->left), right->right);
        return std::make_shared<Node>(left, right);
    }

    static Ptr slice_node(const Ptr& node, long long l, long long r) {
        if (l == r) return nullptr;
        if (l == 0 && r == node->size) return node;
        long long mid = node->left->size;
        if (r <= mid) return slice_node(node->left, l, r);
        if (mid <= l) return slice_node(node->right, l - mid, r - mid);
        return join(slice_node(node->left, l, mid), slice_node(node->right, 0, r - mid));
    }

    // leaf が空なら端の葉を削除し、葉を渡した場合は端に挿入する。
    static Ptr update_end(const Ptr& node, const Ptr& leaf, bool front) {
        if (!node) return leaf;
        if (node->value) {
            if (!leaf) return nullptr;
            return front ? std::make_shared<Node>(leaf, node) : std::make_shared<Node>(node, leaf);
        }
        if (front) return balance(update_end(node->left, leaf, front), node->right);
        return balance(node->left, update_end(node->right, leaf, front));
    }

    static Ptr set_at(const Ptr& node, long long k, const T& x) {
        if (node->value) return std::make_shared<Node>(x);
        long long left_size = node->left->size;
        if (k < left_size) return std::make_shared<Node>(set_at(node->left, k, x), node->right);
        return std::make_shared<Node>(node->left, set_at(node->right, k - left_size, x));
    }

    static void append_values(const Node* node, std::vector<T>& result) {
        if (!node) return;
        if (node->value) {
            result.push_back(*node->value);
            return;
        }
        append_values(node->left.get(), result);
        append_values(node->right.get(), result);
    }

   public:
    PersistentDynamicSequence() = default;

    long long size() const { return root ? root->size : 0; }
    bool empty() const { return !root; }

    T get(long long k) const {
        assert(0 <= k && k < size());
        const Node* node = root.get();
        while (!node->value) {
            long long left_size = node->left->size;
            if (k < left_size) {
                node = node->left.get();
            } else {
                k -= left_size;
                node = node->right.get();
            }
        }
        return *node->value;
    }
    T operator[](long long k) const { return get(k); }
    T front() const { return get(0); }
    T back() const { return get(size() - 1); }

    PersistentDynamicSequence set(long long k, const T& x) const {
        assert(0 <= k && k < size());
        return PersistentDynamicSequence(set_at(root, k, x));
    }

    PersistentDynamicSequence slice(long long l, long long r) const {
        assert(0 <= l && l <= r && r <= size());
        return PersistentDynamicSequence(slice_node(root, l, r));
    }

    PersistentDynamicSequence concat(const PersistentDynamicSequence& other) const {
        assert(other.size() <= std::numeric_limits<long long>::max() - size());
        if (empty()) return other;
        if (other.empty()) return *this;
        return PersistentDynamicSequence(join(root, other.root));
    }

    PersistentDynamicSequence push_front(const T& x) const {
        assert(size() < std::numeric_limits<long long>::max());
        return PersistentDynamicSequence(update_end(root, std::make_shared<Node>(x), true));
    }
    PersistentDynamicSequence push_back(const T& x) const {
        assert(size() < std::numeric_limits<long long>::max());
        return PersistentDynamicSequence(update_end(root, std::make_shared<Node>(x), false));
    }
    PersistentDynamicSequence pop_front() const {
        assert(!empty());
        return PersistentDynamicSequence(update_end(root, nullptr, true));
    }
    PersistentDynamicSequence pop_back() const {
        assert(!empty());
        return PersistentDynamicSequence(update_end(root, nullptr, false));
    }

    std::vector<T> to_vector() const {
        std::vector<T> result;
        result.reserve(size());
        append_values(root.get(), result);
        return result;
    }
};
