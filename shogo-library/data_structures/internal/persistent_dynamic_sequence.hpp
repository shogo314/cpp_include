#pragma once
// https://github.com/shogo314/shogo-library/blob/f4a9584f3adaff8c56df4ff1f20e52ac21156559/src/data_structures/internal/persistent_dynamic_sequence.hpp

#include <memory>
#include <utility>
#include <vector>

namespace internal_persistent_dynamic_sequence {

template <typename Sequence>
struct Split {
    Sequence left, right;
};

template <typename Node>
auto ordered_children(const Node& node, bool reversed) {
    using Ptr = std::shared_ptr<const Node>;
    if (reversed) return std::pair<const Ptr&, const Ptr&>{node.right, node.left};
    return std::pair<const Ptr&, const Ptr&>{node.left, node.right};
}

// 葉に要素を置く永続 AVL 木。集約値の計算と遅延作用の伝搬は Operations が行う。
template <typename Node, typename Operations>
class Tree {
    using Ptr = std::shared_ptr<const Node>;
    const Operations& ops;

    // 高さの差が最大 2 の隣り合う部分木を結合する。
    Ptr balance(const Ptr& left, const Ptr& right) const {
        if (!left) return right;
        if (!right) return left;
        if (left->height > right->height + 1) {
            const auto [a, b] = ops.children(left);
            if (a->height >= b->height) return ops.branch(a, ops.branch(b, right));
            const auto [bl, br] = ops.children(b);
            return ops.branch(ops.branch(a, bl), ops.branch(br, right));
        }
        if (right->height > left->height + 1) {
            const auto [a, b] = ops.children(right);
            if (b->height >= a->height) return ops.branch(ops.branch(left, a), b);
            const auto [al, ar] = ops.children(a);
            return ops.branch(ops.branch(left, al), ops.branch(ar, b));
        }
        return ops.branch(left, right);
    }

   public:
    explicit Tree(const Operations& ops) : ops(ops) {}

    template <typename T>
    Ptr build(const std::vector<T>& values, long long l, long long r) const {
        if (l == r) return nullptr;
        if (r - l == 1) return std::make_shared<Node>(values[l]);
        const long long mid = l + (r - l) / 2;
        return ops.branch(build(values, l, mid), build(values, mid, r));
    }

    // 高い側を下り、左右の高さの差が 1 以下になるところで結合する。
    Ptr join(const Ptr& left, const Ptr& right) const {
        if (!left) return right;
        if (!right) return left;
        if (left->height > right->height + 1) {
            const auto [a, b] = ops.children(left);
            return balance(a, join(b, right));
        }
        if (right->height > left->height + 1) {
            const auto [a, b] = ops.children(right);
            return balance(join(left, a), b);
        }
        return ops.branch(left, right);
    }

    Ptr slice(const Ptr& node, long long l, long long r) const {
        if (l == r) return nullptr;
        if (l == 0 && r == node->size) return node;
        const auto [left, right] = ops.children(node);
        const long long mid = left->size;
        if (r <= mid) return slice(left, l, r);
        if (mid <= l) return slice(right, l - mid, r - mid);
        return join(slice(left, l, mid), slice(right, 0, r - mid));
    }

    std::pair<Ptr, Ptr> split(const Ptr& node, long long k) const {
        if (k == 0) return {nullptr, node};
        if (k == node->size) return {node, nullptr};
        const auto [left, right] = ops.children(node);
        const long long mid = left->size;
        if (k == mid) return {left, right};
        if (k < mid) {
            auto [prefix, suffix] = split(left, k);
            return {std::move(prefix), join(suffix, right)};
        }
        auto [prefix, suffix] = split(right, k - mid);
        return {join(left, prefix), std::move(suffix)};
    }

    Ptr reverse(const Ptr& node, long long l, long long r) const {
        if (r - l <= 1) return node;
        if (l == 0 && r == node->size) return ops.reversed_node(node);
        const auto [left, rest] = split(node, l);
        const auto [middle, right] = split(rest, r - l);
        return join(join(left, ops.reversed_node(middle)), right);
    }

    // 挿入、置換、削除 (leaf が空) のいずれかを行う。
    Ptr edit(const Ptr& node, long long k, const Ptr& leaf, bool insert) const {
        if (!node) return leaf;
        if (node->size == 1) {
            if (!insert) return leaf;
            return k == 0 ? ops.branch(leaf, node) : ops.branch(node, leaf);
        }
        const auto [left, right] = ops.children(node);
        const long long mid = left->size;
        if (k < mid) return balance(edit(left, k, leaf, insert), right);
        return balance(left, edit(right, k - mid, leaf, insert));
    }
};

}  // namespace internal_persistent_dynamic_sequence
