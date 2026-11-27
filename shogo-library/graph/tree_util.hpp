#pragma once

/**
 * @file tree_util.hpp
 * @brief 木に関する関数
 */

#include <algorithm>
#include <cassert>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>
#if __cplusplus >= 202002L
#include <compare>
#endif

#include "tree.hpp"
// https://github.com/shogo314/shogo-library/blob/9270f747aaf6d1ccb08a867b96500ab01bbb8745/src/graph/tree_util.hpp

namespace internal_tree_util {

// s から各頂点への距離と、各頂点へ向かう辺 (s では Edge()) を DFS で求める
template <typename Cost>
std::pair<std::vector<Cost>, std::vector<typename Tree<Cost>::Edge>> tree_distances(const Tree<Cost>& tree, long long s, bool weighted) {
    using Edge = typename Tree<Cost>::Edge;
    long long n = tree.size();
    std::vector<Cost> dist(n);
    std::vector<Edge> prev(n);
    std::vector<long long> stk = {s};
    while (!stk.empty()) {
        long long u = stk.back();
        stk.pop_back();
        for (const auto& e : tree[u]) {
            if (e.id == prev[u].id) continue;
            prev[e.dst] = e;
            dist[e.dst] = dist[u] + (weighted ? e.cost : Cost{1});
            stk.push_back(e.dst);
        }
    }
    return {dist, prev};
}

// 重みなしで c から各頂点への距離と、c のどの隣接頂点の側にあるか (c では -1) を求める
template <typename Cost>
std::pair<std::vector<long long>, std::vector<long long>> branch_depths(const Tree<Cost>& tree, long long c) {
    long long n = tree.size();
    std::vector<long long> dist(n, -1), branch(n, -1);
    std::vector<long long> stk = {c};
    dist[c] = 0;
    while (!stk.empty()) {
        long long u = stk.back();
        stk.pop_back();
        for (const auto& e : tree[u]) {
            if (dist[e.dst] != -1) continue;
            dist[e.dst] = dist[u] + 1;
            branch[e.dst] = u == c ? e.dst : branch[u];
            stk.push_back(e.dst);
        }
    }
    return {dist, branch};
}

// 直径の両端 u, v と、u から各頂点への距離と辺 (tree_distances の結果) を求める
template <typename Cost>
std::tuple<long long, long long, std::vector<Cost>, std::vector<typename Tree<Cost>::Edge>> diameter_endpoints(const Tree<Cost>& tree, bool weighted) {
    assert(tree.size() > 0);
    auto dist0 = tree_distances(tree, 0, weighted).first;
    long long u = std::max_element(dist0.begin(), dist0.end()) - dist0.begin();
    auto [dist, prev] = tree_distances(tree, u, weighted);
    long long v = std::max_element(dist.begin(), dist.end()) - dist.begin();
    return {u, v, std::move(dist), std::move(prev)};
}

}  // namespace internal_tree_util

/**
 * @brief 木の直径の長さ
 *
 * @param tree 木 (頂点数 1 以上、辺の重みは非負)
 * @param weighted = true 重み付きか。false なら辺の本数で測る
 * @return Cost 直径の長さ (頂点数 1 なら 0)
 */
template <typename Cost>
Cost tree_diameter(const Tree<Cost>& tree, bool weighted = true) {
    auto [u, v, dist, prev] = internal_tree_util::diameter_endpoints(tree, weighted);
    return dist[v];
}

/**
 * @brief 木の直径を、長さ・頂点の列・辺の列で求める
 *
 * 一方の端点から他方の端点までの経路を返す。頂点数 1 なら長さ 0、頂点は {0}、辺は空
 * @param tree 木 (頂点数 1 以上、辺の重みは非負)
 * @param weighted = true 重み付きか。false なら辺の本数で測る (cost も辺の本数)
 * @return Path<Cost> 長さ cost・頂点の列 vertices・辺の列 edges
 */
template <typename Cost>
Path<Cost> tree_diameter_restore(const Tree<Cost>& tree, bool weighted = true) {
    auto [u, v, dist, prev] = internal_tree_util::diameter_endpoints(tree, weighted);
    Path<Cost> res{dist[v], {v}, {}};
    for (long long w = v; w != u; w = prev[w].src) {
        res.vertices.push_back(prev[w].src);
        res.edges.push_back(prev[w]);
    }
    std::reverse(res.vertices.begin(), res.vertices.end());
    std::reverse(res.edges.begin(), res.edges.end());
    return res;
}

/**
 * @brief 木の中心 (重みなし)
 *
 * 最も遠い頂点までの辺の本数が最小になる頂点。直径の中点にあたる
 * @param tree 木 (頂点数 1 以上)
 * @return std::vector<long long> 中心 (1 つか 2 つ。2 つなら隣接していて、小さい順)
 */
template <typename Cost>
std::vector<long long> tree_center(const Tree<Cost>& tree) {
    const long long n = tree.size();
    assert(n > 0 && tree.edge_count() == n - 1);
    if (n == 1) return {0};
    std::vector<long long> degree(n), leaves;
    leaves.reserve(n);
    for (long long v = 0; v < n; v++) {
        degree[v] = tree[v].size();
        if (degree[v] == 1) leaves.push_back(v);
    }
    // 葉を層ごとに取り除くと、最後に中心だけが残る
    long long head = 0;
    while (n - head > 2) {
        const long long end = leaves.size();
        assert(head < end);
        for (; head < end; head++) {
            for (const auto& e : tree[leaves[head]]) {
                if (--degree[e.dst] == 1) leaves.push_back(e.dst);
            }
        }
    }
    std::vector<long long> center(leaves.begin() + head, leaves.end());
    std::sort(center.begin(), center.end());
    return center;
}

/**
 * @brief 直径 (重みなし) の端点を、2 点がちょうど直径の両端になるのは異なるグループにあるとき、かつそのときに限るように分ける
 *
 * 直径の長さが偶数なら中心の隣接頂点ごと、奇数なら中心の辺のどちらの側かで分ける
 * @param tree 木 (頂点数 1 以上)
 * @return std::vector<std::vector<long long>> 各グループの頂点 (どれも空でなく、2 つ以上。頂点数 1 なら {{0}})
 */
template <typename Cost>
std::vector<std::vector<long long>> tree_diameter_endpoint_groups(const Tree<Cost>& tree) {
    long long n = tree.size();
    if (n == 1) return {{0}};
    auto center = tree_center(tree);
    long long c = center[0];
    auto [dist, branch] = internal_tree_util::branch_depths(tree, c);
    long long r = *std::max_element(dist.begin(), dist.end());
    std::vector<std::vector<long long>> groups;
    if (center.size() == 2) {
        // c の側は c からの距離が r - 1、もう一方の中心の側は r
        groups.resize(2);
        for (long long v = 0; v < n; v++) {
            bool other = branch[v] == center[1];
            if (dist[v] == (other ? r : r - 1)) groups[other].push_back(v);
        }
        return groups;
    }
    std::vector<long long> id(n, -1);
    for (long long v = 0; v < n; v++) {
        if (dist[v] != r) continue;
        if (id[branch[v]] == -1) {
            id[branch[v]] = groups.size();
            groups.emplace_back();
        }
        groups[id[branch[v]]].push_back(v);
    }
    return groups;
}

/**
 * @brief root を根とする根付き木で、各頂点を根とする部分木を同型なものごとに分類する O(n log n)
 *
 * ハッシュではなく、子の分類番号を並べた列に番号を振るので、衝突しない
 * @return 各頂点の分類番号 (0 から順に振る)。2 つの頂点の部分木が同型なとき、かつそのときに限り同じ番号
 */
template <typename Cost>
std::vector<long long> rooted_tree_isomorphism(const Tree<Cost>& tree, long long root) {
    const long long n = tree.size();
    assert(0 <= root && root < n);
    // BFS の順に並べ、葉の側から番号を決める
    std::vector<long long> order = {root}, parent(n, -1);
    for (long long i = 0; i < static_cast<long long>(order.size()); i++) {
        long long u = order[i];
        for (const auto& e : tree[u]) {
            if (e.dst == parent[u]) continue;
            parent[e.dst] = u;
            order.push_back(e.dst);
        }
    }
    std::vector<std::vector<long long>> children(n);
    std::map<std::vector<long long>, long long> ids;
    std::vector<long long> res(n);
    for (long long i = n - 1; i >= 0; i--) {
        long long u = order[i];
        auto& c = children[u];
        std::sort(c.begin(), c.end());
        auto [it, inserted] = ids.emplace(std::move(c), static_cast<long long>(ids.size()));
        res[u] = it->second;
        if (parent[u] != -1) children[parent[u]].push_back(res[u]);
    }
    return res;
}

/**
 * @brief ラベル付き木の Prüfer 列を求める O(n)
 *
 * 番号が最小の葉を取り除き、その隣接頂点を記録する操作を、残り 2 頂点になるまで繰り返す
 * @param tree 木 (頂点数 n は 2 以上、辺の重みは使わない)
 * @return std::vector<long long> 長さ n - 2 の Prüfer 列
 */
template <typename Cost>
std::vector<long long> prufer_code(const Tree<Cost>& tree) {
    const long long n = tree.size();
    assert(n >= 2 && tree.edge_count() == n - 1);
    std::vector<long long> degree(n);
    for (long long v = 0; v < n; v++) degree[v] = tree[v].size();

    long long scan = 0;
    while (scan < n && degree[scan] != 1) ++scan;
    assert(scan < n);
    long long leaf = scan;
    std::vector<long long> code;
    code.reserve(n - 2);
    for (long long i = 0; i < n - 2; i++) {
        const auto& adjacent = tree[leaf];
        auto it = std::find_if(adjacent.begin(), adjacent.end(), [&](const auto& e) { return degree[e.dst] > 0; });
        assert(it != adjacent.end());
        long long v = it->dst;
        code.push_back(v);
        degree[leaf] = 0;
        // scan より手前で次に葉になれるのは、いま次数が減った頂点だけ
        if (--degree[v] == 1 && v < scan) {
            leaf = v;
        } else {
            do {
                ++scan;
            } while (scan < n && degree[scan] != 1);
            assert(scan < n);
            leaf = scan;
        }
    }
    assert(leaf < n - 1 && degree[n - 1] == 1);
    return code;
}

/**
 * @brief Prüfer 列からラベル付き木を復元する O(n)
 *
 * @param code 長さ n - 2 の Prüfer 列 (各要素は [0, n) の頂点番号)
 * @return Tree<> 頂点数 n の木 (すべての辺の重みは 1)
 */
inline Tree<> prufer_code_decode(const std::vector<long long>& code) {
    const long long n = static_cast<long long>(code.size()) + 2;
    Tree<> tree(n);
    std::vector<long long> degree(n, 1);
    for (long long v : code) {
        assert(0 <= v && v < n);
        ++degree[v];
    }

    long long scan = 0;
    while (degree[scan] != 1) ++scan;
    long long leaf = scan;
    for (long long v : code) {
        tree.add_edge(leaf, v);
        if (--degree[v] == 1 && v < scan) {
            leaf = v;
        } else {
            do {
                ++scan;
            } while (degree[scan] != 1);
            leaf = scan;
        }
    }
    // 番号が最大の頂点は、最後の 2 頂点に必ず残る
    tree.add_edge(leaf, n - 1);
    return tree;
}

/**
 * @brief 頂点番号が一致する無向辺の集合を持つ木か判定する O(n)
 *
 * 空の木と頂点数 1 の木にも対応する。辺の重みと追加順は使わない
 */
template <typename CostA, typename CostB>
bool tree_equal(const Tree<CostA>& a, const Tree<CostB>& b) {
    if (a.size() != b.size()) return false;
    if (a.size() < 2) {
        assert(a.edge_count() == 0 && b.edge_count() == 0);
        return true;
    }
    return prufer_code(a) == prufer_code(b);
}

/** @brief ラベルを無視した木の正規形 */
struct TreeCanonicalForm {
    long long center_count;   //!< 中心の個数 (空の木では 0)
    std::string parentheses;  //!< 正規化した括弧列 (空の木では空文字列)

#if __cplusplus >= 202002L
    auto operator<=>(const TreeCanonicalForm&) const = default;
#else
    bool operator==(const TreeCanonicalForm& other) const { return std::tie(center_count, parentheses) == std::tie(other.center_count, other.parentheses); }
    bool operator!=(const TreeCanonicalForm& other) const { return !(*this == other); }
    bool operator<(const TreeCanonicalForm& other) const { return std::tie(center_count, parentheses) < std::tie(other.center_count, other.parentheses); }
#endif
};

namespace internal_tree_util {

template <typename Cost>
TreeCanonicalForm canonical_form(const Tree<Cost>& tree, std::vector<long long>* preorder = nullptr) {
    const long long n = tree.size();
    if (n == 0) return {0, {}};
    const auto center = tree_center(tree);
    const bool split = center.size() == 2;
    const long long root = split ? n : center.front(), nodes = n + split;
    std::vector<std::vector<long long>> children(nodes);
    std::vector<long long> parent(nodes, -1), order = {root}, layer = {0};
    order.reserve(nodes);
    if (split) {
        children[root] = center;
        // 中心間の辺を元の木でたどらないようにする
        parent[center[0]] = center[1];
        parent[center[1]] = center[0];
        order.insert(order.end(), center.begin(), center.end());
        layer.push_back(1);
    }
    for (long long i = layer.back(); i < nodes;) {
        const long long end = order.size();
        assert(i < end);
        for (; i < end; i++) {
            long long u = order[i];
            for (const auto& e : tree[u]) {
                if (e.dst == parent[u]) continue;
                parent[e.dst] = u;
                children[u].push_back(e.dst);
                order.push_back(e.dst);
            }
        }
        layer.push_back(end);
    }

    // 同じ深さの部分木に、括弧列の辞書順で順位を付ける
    std::vector<long long> rank(nodes);
    for (long long d = static_cast<long long>(layer.size()) - 2; d >= 0; d--) {
        const long long begin = layer[d], end = layer[d + 1];
        std::map<std::vector<long long>, std::vector<long long>> groups;
        for (long long i = begin; i < end; i++) {
            long long u = order[i];
            auto& c = children[u];
            std::sort(c.begin(), c.end(), [&](long long a, long long b) { return std::tie(rank[a], a) < std::tie(rank[b], b); });
            if (begin + 1 == end) continue;
            std::vector<long long> key;
            key.reserve(c.size() + 1);
            for (long long v : c) key.push_back(rank[v]);
            // 子が続く '(' は親を閉じる ')' より小さいので、終端には最大の値を使う
            key.push_back(nodes);
            groups[std::move(key)].push_back(u);
        }
        long long r = 0;
        for (const auto& group : groups) {
            for (long long u : group.second) rank[u] = r;
            ++r;
        }
    }

    std::string parentheses;
    parentheses.reserve(2 * nodes);
    if (preorder) preorder->reserve(n);
    std::vector<long long> stack = {root};
    while (!stack.empty()) {
        long long u = stack.back();
        stack.pop_back();
        if (u == -1) {
            parentheses.push_back(')');
            continue;
        }
        parentheses.push_back('(');
        if (preorder && u < n) preorder->push_back(u);
        stack.push_back(-1);
        stack.insert(stack.end(), children[u].rbegin(), children[u].rend());
    }
    return {static_cast<long long>(center.size()), std::move(parentheses)};
}

}  // namespace internal_tree_util

/**
 * @brief 根なし木の正規形を求める O(n log n)
 *
 * 中心が 1 つならそこを根にし、2 つなら中心間の辺に仮の根を挿入する。
 * 子の括弧列を辞書順に並べた根の括弧列と、中心の個数を返す。同型な木の正規形は一致する
 */
template <typename Cost>
TreeCanonicalForm tree_canonical_form(const Tree<Cost>& tree) {
    return internal_tree_util::canonical_form(tree);
}

/**
 * @brief 頂点番号を付け替えて無向辺の集合を一致させられるか判定する O(n log n)
 *
 * 空の木と頂点数 1 の木にも対応する。辺の重みと追加順は使わない
 */
template <typename CostA, typename CostB>
bool tree_isomorphic(const Tree<CostA>& a, const Tree<CostB>& b) {
    const long long n = a.size();
    if (n != b.size()) return false;
    if (n <= 2) return tree_equal(a, b);
    return tree_canonical_form(a) == tree_canonical_form(b);
}

/** @brief 2 本の木の同型写像 */
struct TreeIsomorphism {
    std::vector<long long> mapping;  //!< a の頂点 v に対応する b の頂点は mapping[v]
};

/**
 * @brief 2 本の木の同型写像を 1 つ求める O(n log n)
 *
 * 同型でなければ std::nullopt。空の木どうしなら空の写像。辺の重みと追加順は使わない
 */
template <typename CostA, typename CostB>
std::optional<TreeIsomorphism> tree_isomorphic_restore(const Tree<CostA>& a, const Tree<CostB>& b) {
    const long long n = a.size();
    if (n != b.size()) return std::nullopt;
    std::vector<long long> order_a, order_b;
    auto form_a = internal_tree_util::canonical_form(a, &order_a);
    auto form_b = internal_tree_util::canonical_form(b, &order_b);
    if (form_a != form_b) return std::nullopt;
    std::vector<long long> mapping(n);
    for (long long i = 0; i < n; i++) mapping[order_a[i]] = order_b[i];
    return TreeIsomorphism{std::move(mapping)};
}
