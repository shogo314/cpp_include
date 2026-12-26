#pragma once

/**
 * @file persistent-foldable-dynamic-sequence.hpp
 * @brief 区間集約付き永続動的列
 */

#include <algorithm>
#include <cassert>
#include <limits>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

#include "../algebra/acted-monoid.hpp"
#include "../utility/traits.hpp"
#include "internal/persistent_dynamic_sequence.hpp"
// https://github.com/shogo314/shogo-library/blob/6842d834f471004524292699c514e254ca138c04/src/data_structures/persistent-foldable-dynamic-sequence.hpp

namespace internal_persistent_foldable_dynamic_sequence {
#if __cplusplus < 202002L
template <typename M, typename = void>
struct has_action : std::false_type {};
template <typename M>
struct has_action<M, std::void_t<typename M::F>> : std::true_type {};
#endif

struct NoAction {
    using F = NoAction;
};
}  // namespace internal_persistent_foldable_dynamic_sequence

/**
 * @brief 区間集約・区間作用ができる永続動的列
 *
 * 要素順にモノイドで集約する。作用素付きモノイドを渡すと区間作用もできる。
 * @tparam M モノイドか作用素付きモノイド
 */
template <typename M>
class PersistentFoldableDynamicSequence {
   public:
    using S = typename M::S;
#if __cplusplus >= 202002L
    static constexpr bool acted = requires { typename M::F; };
#else
    static constexpr bool acted = internal_persistent_foldable_dynamic_sequence::has_action<M>::value;
#endif
    using F = typename std::conditional_t<acted, M, internal_persistent_foldable_dynamic_sequence::NoAction>::F;

   private:
#if __cplusplus >= 202002L
    static_assert(!acted || !requires(const M& m, const F& f, const S& x) { m.mapping(f, x, 0LL, 0LL); }, "PersistentFoldableDynamicSequence: mapping(f, x, l, r) は使えない");
#else
    static_assert(!acted || !internal_acted_monoid::has_mapping_lr<M>::value, "PersistentFoldableDynamicSequence: mapping(f, x, l, r) は使えない");
#endif
    using Pending = std::conditional_t<acted, std::optional<F>, internal_persistent_foldable_dynamic_sequence::NoAction>;

    struct Traversal {
        Pending action;
        bool reversed = false;
    };

    struct Node;
    using Ptr = std::shared_ptr<const Node>;

    struct Node {
        Ptr left, right;
        S product, reverse_product;
        long long size;
        int height;
        Pending pending;
        bool reversed = false;

        explicit Node(const S& x) : product(x), reverse_product(x), size(1), height(1), pending() {}
        Node(const Ptr& l, const Ptr& r, const S& x, const S& rx, const Pending& pending = {}, bool reversed = false)
            : left(l), right(r), product(x), reverse_product(rx), size(l->size + r->size), height(1 + std::max(l->height, r->height)), pending(pending), reversed(reversed) {}
    };

    M m;
    Ptr root;

    using Tree = internal_persistent_dynamic_sequence::Tree<Node, PersistentFoldableDynamicSequence>;
    friend Tree;

    PersistentFoldableDynamicSequence(const M& m, Ptr root) : m(m), root(std::move(root)) {}

    Ptr branch(const Ptr& left, const Ptr& right) const {
        return std::make_shared<Node>(left, right, m.op(left->product, right->product), m.op(right->reverse_product, left->reverse_product));
    }

    S read_product(const Node* node, const Traversal& inherited) const {
        const S& product = inherited.reversed ? node->reverse_product : node->product;
        if constexpr (acted) {
            if (inherited.action) return acted_monoid::apply_mapping(m, *inherited.action, product, 0, node->size);
        }
        return product;
    }

    Pending compose(const Pending& newer, const Pending& older) const {
        if constexpr (acted) {
            if (!newer) return older;
            if (!older) return newer;
            return m.composition(*newer, *older);
        } else {
            return {};
        }
    }

    Traversal descend(const Node* node, const Traversal& inherited) const {
        return {compose(inherited.action, node->pending), inherited.reversed != node->reversed};
    }

    Ptr reversed_node(const Ptr& node) const {
        if (node->size == 1) return node;
        return std::make_shared<Node>(node->left, node->right, node->reverse_product, node->product, node->pending, !node->reversed);
    }

    Ptr transform(const Ptr& node, const Traversal& inherited) const {
        if constexpr (acted) {
            if (inherited.action) {
                const S value = read_product(node.get(), inherited);
                if (node->size == 1) return std::make_shared<Node>(value);
                const S reverse_value = read_product(node.get(), {inherited.action, !inherited.reversed});
                const auto state = descend(node.get(), inherited);
                return std::make_shared<Node>(node->left, node->right, value, reverse_value, state.action, state.reversed);
            }
        }
        return inherited.reversed ? reversed_node(node) : node;
    }

    // 木の形を変える前に、親に残っている作用と反転を両方の子へ渡す。
    std::pair<Ptr, Ptr> children(const Ptr& node) const {
        const Traversal state{node->pending, node->reversed};
        const auto [left, right] = internal_persistent_dynamic_sequence::ordered_children(*node, state.reversed);
        return {transform(left, state), transform(right, state)};
    }

    S prod_node(const Node* node, long long l, long long r, const Traversal& inherited) const {
        if (l == 0 && r == node->size) return read_product(node, inherited);
        const auto state = descend(node, inherited);
        const auto [left, right] = internal_persistent_dynamic_sequence::ordered_children(*node, state.reversed);
        const long long mid = left->size;
        if (r <= mid) return prod_node(left.get(), l, r, state);
        if (mid <= l) return prod_node(right.get(), l - mid, r - mid, state);
        return m.op(prod_node(left.get(), l, mid, state), prod_node(right.get(), 0, r - mid, state));
    }

    template <typename Pred>
    long long max_right_node(const Node* node, long long l, const Traversal& inherited, Pred& pred, S& product) const {
        if (l == 0) {
            const S next = m.op(product, read_product(node, inherited));
            if (pred(next)) {
                product = next;
                return node->size;
            }
            if (node->size == 1) return 0;
        }
        const auto state = descend(node, inherited);
        const auto [left, right] = internal_persistent_dynamic_sequence::ordered_children(*node, state.reversed);
        const long long mid = left->size;
        if (l < mid) {
            const long long r = max_right_node(left.get(), l, state, pred, product);
            if (r < mid) return r;
        }
        return mid + max_right_node(right.get(), std::max(0LL, l - mid), state, pred, product);
    }

    template <typename Pred>
    long long min_left_node(const Node* node, long long r, const Traversal& inherited, Pred& pred, S& product) const {
        if (r == node->size) {
            const S next = m.op(read_product(node, inherited), product);
            if (pred(next)) {
                product = next;
                return 0;
            }
            if (node->size == 1) return 1;
        }
        const auto state = descend(node, inherited);
        const auto [left, right] = internal_persistent_dynamic_sequence::ordered_children(*node, state.reversed);
        const long long mid = left->size;
        if (mid < r) {
            const long long l = min_left_node(right.get(), r - mid, state, pred, product);
            if (l > 0) return mid + l;
        }
        return min_left_node(left.get(), std::min(r, mid), state, pred, product);
    }

    Ptr apply_node(const Ptr& node, long long l, long long r, const Pending& action) const {
        if (l == 0 && r == node->size) return transform(node, {action});
        const auto [left, right] = children(node);
        const long long mid = left->size;
        if (r <= mid) return branch(apply_node(left, l, r, action), right);
        if (mid <= l) return branch(left, apply_node(right, l - mid, r - mid, action));
        return branch(apply_node(left, l, mid, action), apply_node(right, 0, r - mid, action));
    }

    void append_values(const Node* node, const Traversal& inherited, std::vector<S>& result) const {
        if (node->size == 1) {
            result.push_back(read_product(node, inherited));
            return;
        }
        const auto state = descend(node, inherited);
        const auto [left, right] = internal_persistent_dynamic_sequence::ordered_children(*node, state.reversed);
        append_values(left.get(), state, result);
        append_values(right.get(), state, result);
    }

   public:
    using Split = internal_persistent_dynamic_sequence::Split<PersistentFoldableDynamicSequence>;

    explicit PersistentFoldableDynamicSequence(M m = M()) : m(std::move(m)) {}
    explicit PersistentFoldableDynamicSequence(const std::vector<S>& values, M m = M())
        : m(std::move(m)), root(Tree(*this).build(values, 0, static_cast<long long>(values.size()))) {}

    long long size() const { return root ? root->size : 0; }
    bool empty() const { return !root; }

    S prod(long long l, long long r) const {
        assert(0 <= l && l <= r && r <= size());
        return l == r ? m.e() : prod_node(root.get(), l, r, {});
    }
    S all_prod() const { return root ? root->product : m.e(); }

    template <typename Pred>
    long long max_right(long long l, Pred pred) const {
        assert(0 <= l && l <= size());
        S product = m.e();
        assert(pred(product));
        if (l == size()) return l;
        return max_right_node(root.get(), l, {}, pred, product);
    }

    template <typename Pred>
    long long min_left(long long r, Pred pred) const {
        assert(0 <= r && r <= size());
        S product = m.e();
        assert(pred(product));
        if (r == 0) return 0;
        return min_left_node(root.get(), r, {}, pred, product);
    }

    S get(long long k) const {
        assert(0 <= k && k < size());
        return prod_node(root.get(), k, k + 1, {});
    }
    S operator[](long long k) const { return get(k); }
    S front() const { return get(0); }
    S back() const { return get(size() - 1); }

    PersistentFoldableDynamicSequence set(long long k, const S& x) const {
        assert(0 <= k && k < size());
        return PersistentFoldableDynamicSequence(m, Tree(*this).edit(root, k, std::make_shared<Node>(x), false));
    }
    PersistentFoldableDynamicSequence insert(long long k, const S& x) const {
        assert(0 <= k && k <= size());
        assert(size() < std::numeric_limits<long long>::max());
        return PersistentFoldableDynamicSequence(m, Tree(*this).edit(root, k, std::make_shared<Node>(x), true));
    }
    PersistentFoldableDynamicSequence erase(long long k) const {
        assert(0 <= k && k < size());
        return PersistentFoldableDynamicSequence(m, Tree(*this).edit(root, k, nullptr, false));
    }
    PersistentFoldableDynamicSequence push_front(const S& x) const { return insert(0, x); }
    PersistentFoldableDynamicSequence push_back(const S& x) const { return insert(size(), x); }
    PersistentFoldableDynamicSequence pop_front() const { return erase(0); }
    PersistentFoldableDynamicSequence pop_back() const { return erase(size() - 1); }

    PersistentFoldableDynamicSequence slice(long long l, long long r) const {
        assert(0 <= l && l <= r && r <= size());
        return PersistentFoldableDynamicSequence(m, Tree(*this).slice(root, l, r));
    }

    Split split(long long k) const {
        assert(0 <= k && k <= size());
        auto [left, right] = Tree(*this).split(root, k);
        return {PersistentFoldableDynamicSequence(m, std::move(left)), PersistentFoldableDynamicSequence(m, std::move(right))};
    }

    PersistentFoldableDynamicSequence reverse(long long l, long long r) const {
        assert(0 <= l && l <= r && r <= size());
        return PersistentFoldableDynamicSequence(m, Tree(*this).reverse(root, l, r));
    }

    // 両方の列で同じモノイド演算・作用を使っていることが前提。
    PersistentFoldableDynamicSequence concat(const PersistentFoldableDynamicSequence& other) const {
        assert(other.size() <= std::numeric_limits<long long>::max() - size());
        if (empty()) return other;
        if (other.empty()) return *this;
        return PersistentFoldableDynamicSequence(m, Tree(*this).join(root, other.root));
    }

#if __cplusplus >= 202002L
    PersistentFoldableDynamicSequence apply(long long l, long long r, const F& f) const
        requires(acted)
    {
#else
    template <bool Enabled = acted, ENABLE_IF_T(Enabled&& acted)>
    PersistentFoldableDynamicSequence apply(long long l, long long r, const F& f) const {
#endif
        assert(0 <= l && l <= r && r <= size());
    if (l == r) return *this;
    return PersistentFoldableDynamicSequence(m, apply_node(root, l, r, Pending(f)));
}

std::vector<S>
to_vector() const {
    std::vector<S> result;
    if (root) {
        result.reserve(size());
        append_values(root.get(), {}, result);
    }
    return result;
}
}
;
