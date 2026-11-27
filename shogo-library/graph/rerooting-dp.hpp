#pragma once

/**
 * @file rerooting-dp.hpp
 * @brief 全方位木DP
 */
#include <algorithm>
#include <cassert>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

#include "tree.hpp"
// https://github.com/shogo314/shogo-library/blob/9270f747aaf6d1ccb08a867b96500ab01bbb8745/src/graph/rerooting-dp.hpp

/** @brief 辺を切ったときの両側の DP 値 */
template <typename V>
struct RerootingDPEdge {
    long long src;  //!< 辺の片端 (頂点 0 を根としたときの親)
    long long dst;  //!< 辺のもう片端 (子)
    V src_dp;       //!< src 側の成分を src で根付けた DP 値
    V dst_dp;       //!< dst 側の成分を dst で根付けた DP 値
};

/** @brief 木全体と、各辺を切ったときの全方位木 DP の結果 */
template <typename V>
struct RerootingDP {
    std::vector<V> vertices;                //!< 頂点番号順の木全体の DP 値
    std::vector<RerootingDPEdge<V>> edges;  //!< 辺番号順の両側の DP 値
};

namespace internal_rerooting_dp {

template <bool WithEdges, typename V, typename E, class Merge, class AddEdge, class AddNode, typename Cost>
RerootingDP<V> solve(const Tree<Cost>& tree, const E& e, Merge& merge, AddEdge& addedge, AddNode& addnode) {
    static_assert(std::is_invocable_r_v<E, Merge, E, E>);
    static_assert(std::is_invocable_r_v<E, AddEdge, V, Cost, long long>);
    static_assert(std::is_invocable_r_v<V, AddNode, E, long long>);
    const long long n = tree.size();
    assert(tree.edge_count() == std::max(0LL, n - 1));
    if (n == 0) return {};
    std::vector<long long> order = {0}, parent_edge(n, -1);
    order.reserve(n);
    for (long long i = 0; i < static_cast<long long>(order.size()); i++) {
        long long u = order[i];
        for (const auto& edge : tree[u]) {
            if (edge.id == parent_edge[u]) continue;
            assert(edge.dst != 0 && parent_edge[edge.dst] == -1);
            parent_edge[edge.dst] = edge.id;
            order.push_back(edge.dst);
        }
    }
    assert(static_cast<long long>(order.size()) == n);

    std::vector<V> subdp(n);
    for (auto it = order.rbegin(); it != order.rend(); ++it) {
        long long u = *it;
        E merged = e;
        for (auto edge : tree[u]) {
            if (edge.id == parent_edge[u]) continue;
            merged = merge(merged, addedge(subdp[edge.dst], edge.cost, edge.id));
        }
        subdp[u] = addnode(merged, u);
    }

    RerootingDP<V> result{std::vector<V>(n), {}};
    if constexpr (WithEdges) result.edges = std::vector<RerootingDPEdge<V>>(tree.edge_count());
    std::vector<E> from_parent(n, e), suffix;
    for (long long u : order) {
        const auto& adjacent = tree[u];
        suffix.clear();
        suffix.push_back(e);
        for (auto it = adjacent.rbegin(); it != adjacent.rend(); ++it) {
            if (it->id == parent_edge[u]) continue;
            const long long last = static_cast<long long>(suffix.size()) - 1;
            suffix.push_back(e);
            suffix.back() = merge(suffix[last], addedge(subdp[it->dst], it->cost, it->id));
        }
        result.vertices[u] = addnode(merge(from_parent[u], suffix.back()), u);
        E prefix = from_parent[u];
        long long remaining = static_cast<long long>(suffix.size()) - 1;
        for (const auto& edge : adjacent) {
            if (edge.id == parent_edge[u]) continue;
            --remaining;
            if constexpr (WithEdges) {
                auto& cut = result.edges[edge.id];
                cut.src = u;
                cut.dst = edge.dst;
                cut.src_dp = addnode(merge(prefix, suffix[remaining]), u);
                from_parent[edge.dst] = addedge(cut.src_dp, edge.cost, edge.id);
                prefix = merge(prefix, addedge(subdp[edge.dst], edge.cost, edge.id));
                // 子側の値はここが最後の参照
                cut.dst_dp = std::move(subdp[edge.dst]);
            } else {
                from_parent[edge.dst] = addedge(addnode(merge(prefix, suffix[remaining]), u), edge.cost, edge.id);
                prefix = merge(prefix, addedge(subdp[edge.dst], edge.cost, edge.id));
            }
        }
    }
    return result;
}

template <typename T>
using SumType = std::conditional_t<std::is_integral_v<T> && (sizeof(T) < sizeof(long long)), long long, T>;

}  // namespace internal_rerooting_dp

/**
 * @brief 全方位木DP
 * dp[u] = addnode(merge(addedge(dp[v1], uv1.cost, uv1.id), merge(addedge(dp[v2], uv2.cost, uv2.id), ...)), u) v_iはuの子
 *
 * @tparam E 可換モノイド
 * @tparam V DPの型
 * @param tree
 * @param e 可換モノイドの単位元
 * @param merge (E,E)->E 可換
 * @param addedge (V,Cost,long long)->E 辺の番号は long long で渡す (int で受け取ってもよい)
 * @param addnode (E,long long)->V 頂点番号は long long で渡す (int で受け取ってもよい)
 * @return std::vector<V>
 */
template <typename E, typename V = E, class Merge, class AddEdge, class AddNode, typename Cost>
std::vector<V> rerooting_dp(const Tree<Cost>& tree, E e, Merge merge, AddEdge addedge, AddNode addnode) {
    return internal_rerooting_dp::solve<false, V>(tree, e, merge, addedge, addnode).vertices;
}

/**
 * @brief 木全体の DP と各辺を切ったときの両側の DP 値
 *
 * 辺側の値は切った辺に対する addedge を適用する前の値 (型 V)。
 * edges[id] の src と dst が各 DP 値の根。辺の向きは頂点 0 を根とした親から子
 */
template <typename E, typename V = E, class Merge, class AddEdge, class AddNode, typename Cost>
RerootingDP<V> rerooting_dp_with_edges(const Tree<Cost>& tree, E e, Merge merge, AddEdge addedge, AddNode addnode) {
    return internal_rerooting_dp::solve<true, V>(tree, e, merge, addedge, addnode);
}

/**
 * @brief 最も遠い頂点までの距離
 */
template <typename Cost>
inline std::vector<Cost> farthest_node_dist(const Tree<Cost>& tree) {
    return rerooting_dp(
        tree,
        Cost{},
        [](Cost a, Cost b) { return std::max<Cost>(a, b); },
        [](Cost a, Cost c, long long) { return a + c; },
        [](Cost a, long long) { return a; });
}

/** @brief 指定頂点までの距離と、その頂点の番号 */
template <typename Distance>
struct TargetDistance {
    Distance distance;
    long long vertex;
};

/** @brief 最遠距離と、その距離にある頂点の個数 */
template <typename Distance>
struct FarthestNodeDistance {
    Distance distance;
    long long count;
};

namespace internal_rerooting_dp {

inline std::vector<bool> mark_targets(long long n, const std::vector<long long>& targets) {
    std::vector<bool> marked(n);
    for (long long v : targets) {
        assert(0 <= v && v < n);
        marked[v] = true;
    }
    return marked;
}

template <bool Farthest, bool Restore, typename Cost>
auto selected_node_dist(const Tree<Cost>& tree, const std::vector<long long>& targets) {
    using Distance = SumType<Cost>;
    using Entry = std::conditional_t<Restore, TargetDistance<Distance>, Distance>;
    using Value = std::optional<Entry>;
    const auto marked = mark_targets(tree.size(), targets);
    auto better = [](const Distance& a, const Distance& b) {
        if constexpr (Farthest) return b < a;
        return a < b;
    };
    auto distance = [](auto& entry) -> auto& {
        if constexpr (Restore) {
            return entry.distance;
        } else {
            return entry;
        }
    };
    auto merge = [&](const Value& a, const Value& b) -> Value {
        if (!a) return b;
        if (!b) return a;
        if (better(distance(*b), distance(*a))) return b;
        if constexpr (Restore) {
            if (!better(distance(*a), distance(*b)) && b->vertex < a->vertex) return b;
        }
        return a;
    };
    return rerooting_dp(
        tree,
        Value{},
        merge,
        [&](Value a, const Cost& c, long long) {
            if (a) distance(*a) = static_cast<Distance>(distance(*a) + static_cast<Distance>(c));
            return a;
        },
        [&](const Value& a, long long u) -> Value {
            if (!marked[u]) return a;
            if constexpr (Restore) {
                return merge(a, Entry{Distance{}, u});
            } else {
                return merge(a, Distance{});
            }
        });
}

template <typename Cost, typename IsTarget>
auto farthest_node_dist_with_count(const Tree<Cost>& tree, IsTarget is_target) {
    using Distance = SumType<Cost>;
    using Value = FarthestNodeDistance<Distance>;
    auto merge = [](const Value& a, const Value& b) -> Value {
        if (a.count == 0) return b;
        if (b.count == 0) return a;
        if (a.distance < b.distance) return b;
        if (b.distance < a.distance) return a;
        return {a.distance, a.count + b.count};
    };
    return rerooting_dp(
        tree,
        Value{},
        merge,
        [](Value a, const Cost& cost, long long) {
            if (a.count != 0) a.distance = static_cast<Distance>(a.distance + static_cast<Distance>(cost));
            return a;
        },
        [&](const Value& a, long long u) { return is_target(u) ? merge(a, Value{Distance{}, 1}) : a; });
}

}  // namespace internal_rerooting_dp

/**
 * @brief 各頂点から指定頂点集合のうち最も近い頂点までの距離
 *
 * targets は頂点番号の列 (重複可)。空なら各要素は std::nullopt。
 * 距離は単純路の辺重みの和。辺の重みが負でもよい
 */
template <typename Cost>
auto nearest_node_dist(const Tree<Cost>& tree, const std::vector<long long>& targets) {
    return internal_rerooting_dp::selected_node_dist<false, false>(tree, targets);
}

/**
 * @brief 指定頂点集合のうち最も近い頂点と、その頂点までの距離
 *
 * 同距離なら番号が最小の頂点。targets が空なら各要素は std::nullopt
 */
template <typename Cost>
auto nearest_node_dist_restore(const Tree<Cost>& tree, const std::vector<long long>& targets) {
    return internal_rerooting_dp::selected_node_dist<false, true>(tree, targets);
}

/**
 * @brief 各頂点から指定頂点集合のうち最も遠い頂点までの距離
 *
 * targets は頂点番号の列 (重複可)。空なら各要素は std::nullopt。
 * 距離は単純路の辺重みの和。辺の重みが負でもよい
 */
template <typename Cost>
auto farthest_node_dist(const Tree<Cost>& tree, const std::vector<long long>& targets) {
    return internal_rerooting_dp::selected_node_dist<true, false>(tree, targets);
}

/**
 * @brief 指定頂点集合のうち最も遠い頂点と、その頂点までの距離
 *
 * 同距離なら番号が最小の頂点。targets が空なら各要素は std::nullopt
 */
template <typename Cost>
auto farthest_node_dist_restore(const Tree<Cost>& tree, const std::vector<long long>& targets) {
    return internal_rerooting_dp::selected_node_dist<true, true>(tree, targets);
}

/**
 * @brief 各頂点からの最遠距離と、その距離にある頂点の個数
 *
 * 自分自身も距離 0 の候補に含める。辺の重みが負でもよい
 */
template <typename Cost>
auto farthest_node_dist_with_count(const Tree<Cost>& tree) {
    return internal_rerooting_dp::farthest_node_dist_with_count(tree, [](long long) { return true; });
}

/**
 * @brief 各頂点から指定頂点への最遠距離と、その距離にある指定頂点の個数
 *
 * targets は頂点番号の列 (重複可)。空なら各要素は std::nullopt
 */
template <typename Cost>
auto farthest_node_dist_with_count(const Tree<Cost>& tree, const std::vector<long long>& targets) {
    using Value = FarthestNodeDistance<internal_rerooting_dp::SumType<Cost>>;
    const auto marked = internal_rerooting_dp::mark_targets(tree.size(), targets);
    auto dp = internal_rerooting_dp::farthest_node_dist_with_count(tree, [&](long long u) { return marked[u]; });
    std::vector<std::optional<Value>> result(tree.size());
    for (long long u = 0; u < tree.size(); u++) {
        if (dp[u].count != 0) result[u] = std::move(dp[u]);
    }
    return result;
}

namespace internal_rerooting_dp {

template <typename Sum, typename TotalWeight, typename Cost, typename GetWeight>
std::vector<Sum> distance_sums(const Tree<Cost>& tree, GetWeight get_weight) {
    struct State {
        Sum distance_sum;
        TotalWeight weight_sum;
    };
    auto dp = rerooting_dp(
        tree,
        State{},
        [](const State& a, const State& b) {
            return State{static_cast<Sum>(a.distance_sum + b.distance_sum), static_cast<TotalWeight>(a.weight_sum + b.weight_sum)};
        },
        [](const State& a, const Cost& c, long long) { return State{static_cast<Sum>(a.distance_sum + a.weight_sum * c), a.weight_sum}; },
        [&](const State& a, long long u) { return State{a.distance_sum, static_cast<TotalWeight>(a.weight_sum + get_weight(u))}; });
    std::vector<Sum> result;
    result.reserve(tree.size());
    for (auto& state : dp) result.push_back(std::move(state.distance_sum));
    return result;
}

template <typename Sum, typename Cost, typename GetWeight>
std::vector<Sum> squared_distance_sums(const Tree<Cost>& tree, GetWeight get_weight) {
    struct State {
        Sum weight_sum;
        Sum distance_sum;
        Sum squared_sum;
    };
    auto dp = rerooting_dp(
        tree,
        State{},
        [](const State& a, const State& b) {
            return State{static_cast<Sum>(a.weight_sum + b.weight_sum), static_cast<Sum>(a.distance_sum + b.distance_sum),
                         static_cast<Sum>(a.squared_sum + b.squared_sum)};
        },
        [](const State& a, const Cost& cost, long long) {
            const auto c = static_cast<Sum>(cost);
            const Sum shifted_sum = a.distance_sum + c * a.weight_sum;
            // (d + c)^2 = d^2 + c*d + c*(d + c)
            return State{a.weight_sum, shifted_sum, static_cast<Sum>(a.squared_sum + c * a.distance_sum + c * shifted_sum)};
        },
        [&](const State& a, long long u) {
            return State{static_cast<Sum>(a.weight_sum + get_weight(u)), a.distance_sum, a.squared_sum};
        });
    std::vector<Sum> result;
    result.reserve(tree.size());
    for (auto& state : dp) result.push_back(std::move(state.squared_sum));
    return result;
}

}  // namespace internal_rerooting_dp

/**
 * @brief 他の全ての頂点との距離の合計
 */
template <typename Cost>
std::vector<Cost> distance_sums(const Tree<Cost>& tree) {
    return internal_rerooting_dp::distance_sums<Cost, long long>(tree, [](long long) { return 1LL; });
}

/**
 * @brief 各頂点 u について sum_v weights[v] * dist(u, v) を求める
 *
 * 頂点の重みは負でもよい。積の型が long long より小さい整数型なら long long で集計する
 */
template <typename Cost, typename Weight>
auto distance_sums(const Tree<Cost>& tree, const std::vector<Weight>& weights) {
    assert(static_cast<long long>(weights.size()) == tree.size());
    using Sum = internal_rerooting_dp::SumType<decltype(std::declval<Weight>() * std::declval<Cost>())>;
    return internal_rerooting_dp::distance_sums<Sum, Sum>(tree, [&](long long v) { return static_cast<Sum>(weights[v]); });
}

/**
 * @brief 各頂点から他のすべての頂点への距離の二乗和
 *
 * Sum を指定すると、その型で集計する。既定は Cost の積の型 (狭い整数型は long long)
 */
template <typename Sum = void, typename Cost>
auto squared_distance_sums(const Tree<Cost>& tree) {
    using Product = decltype(std::declval<Cost>() * std::declval<Cost>());
    using Value = std::conditional_t<std::is_void_v<Sum>, internal_rerooting_dp::SumType<Product>, Sum>;
    return internal_rerooting_dp::squared_distance_sums<Value>(tree, [](long long) { return static_cast<Value>(1); });
}

/**
 * @brief 各頂点 u について sum_v weights[v] * dist(u, v)^2 を求める
 *
 * Sum を指定すると、その型で集計する。頂点の重みは負でもよい
 */
template <typename Sum = void, typename Cost, typename Weight>
auto squared_distance_sums(const Tree<Cost>& tree, const std::vector<Weight>& weights) {
    assert(static_cast<long long>(weights.size()) == tree.size());
    using Product = decltype(std::declval<Weight>() * std::declval<Cost>() * std::declval<Cost>());
    using Value = std::conditional_t<std::is_void_v<Sum>, internal_rerooting_dp::SumType<Product>, Sum>;
    return internal_rerooting_dp::squared_distance_sums<Value>(tree, [&](long long v) { return static_cast<Value>(weights[v]); });
}

/**
 * @brief その頂点を含む連結な部分グラフの個数
 */
template <typename V, typename Cost>
inline std::vector<V> connected_subgraph_count(const Tree<Cost>& tree) {
    return rerooting_dp(
        tree,
        V(1),
        [](V a, V b) { return a * b; },
        [](V a, Cost, long long) { return a + 1; },
        [](V a, long long) { return a; });
}

/** @brief ある頂点を含む場合・含まない場合の最大重み独立集合の重み */
template <typename Weight>
struct MaximumWeightIndependentSet {
    Weight included;
    Weight excluded;
};

/**
 * @brief 各頂点を必ず含む場合と含まない場合の最大重み独立集合の重み
 *
 * 頂点の重みは負でもよい。含まない場合は空集合も選べる。辺の重みは使わない
 */
template <typename Cost, typename Weight>
auto maximum_weight_independent_set_by_vertex(const Tree<Cost>& tree, const std::vector<Weight>& weights) {
    assert(static_cast<long long>(weights.size()) == tree.size());
    using Sum = internal_rerooting_dp::SumType<Weight>;
    using State = MaximumWeightIndependentSet<Sum>;
    return rerooting_dp(
        tree,
        State{},
        [](const State& a, const State& b) { return State{a.included + b.included, a.excluded + b.excluded}; },
        [](const State& a, const Cost&, long long) { return State{a.excluded, std::max(a.included, a.excluded)}; },
        [&](const State& a, long long u) { return State{a.included + static_cast<Sum>(weights[u]), a.excluded}; });
}

/** @brief ある辺を使う場合・使わない場合の最大重みマッチングの重み */
template <typename Weight>
struct MaximumWeightMatching {
    Weight included;
    Weight excluded;
};

/**
 * @brief 各辺を必ず使う場合と使わない場合の最大重みマッチングの重み
 *
 * 辺番号順に返す。辺の重みは負でもよい。使わない場合は空マッチングも選べる
 */
template <typename Cost>
auto maximum_weight_matching_by_edge(const Tree<Cost>& tree) {
    using Sum = internal_rerooting_dp::SumType<Cost>;
    struct State {
        Sum unmatched;  // 根をマッチさせないときの最大重み
        Sum gain;       // 根のマッチを許したときの増分
    };
    auto cuts = rerooting_dp_with_edges(
        tree,
        State{},
        [](const State& a, const State& b) { return State{a.unmatched + b.unmatched, std::max(a.gain, b.gain)}; },
        [](const State& child, const Cost& cost, long long) {
            const Sum weight = static_cast<Sum>(cost);
            // この辺を使うなら、子の成分では子をマッチさせられない
            return State{child.unmatched + child.gain, child.gain < weight ? weight - child.gain : Sum{}};
        },
        [](const State& a, long long) { return a; });
    std::vector<MaximumWeightMatching<Sum>> result;
    result.reserve(tree.edge_count());
    for (const auto& e : tree.edges()) {
        const auto& cut = cuts.edges[e.id];
        const Sum unmatched = cut.src_dp.unmatched + cut.dst_dp.unmatched;
        result.push_back({unmatched + static_cast<Sum>(e.cost), unmatched + cut.src_dp.gain + cut.dst_dp.gain});
    }
    return result;
}
