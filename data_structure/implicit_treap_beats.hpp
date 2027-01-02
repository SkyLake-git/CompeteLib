#pragma once
#include <algorithm>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>
#include <utility>
#include <vector>

#include "./implicit_treap.hpp"

namespace detail {
    template<class T, class SumT>
    struct beats_summary {
        static constexpr T NEG_INF = std::numeric_limits<T>::min(), POS_INF = std::numeric_limits<T>::max();
        SumT sum = 0;
        T min = POS_INF, max = NEG_INF;
        int len = 0;

        static constexpr beats_summary identity() { return {}; }
        static constexpr beats_summary from_value(T v) { return {SumT(v), v, v, 1}; }

        static constexpr beats_summary merge(const beats_summary &a, const beats_summary &b) {
            return {a.sum + b.sum, std::min(a.min, b.min), std::max(a.max, b.max), a.len + b.len};
        }
    };

    template<class T, class SumT>
    struct beats_node {
        static constexpr T NEG_INF = std::numeric_limits<T>::min(), POS_INF = std::numeric_limits<T>::max();
        T val;
        SumT sum;
        T max1, max2, min1, min2, lazy_add = 0;
        int max_c = 1, min_c = 1, l = -1, r = -1, cnt = 1;
        std::uint64_t priority;
        bool rev = false;

        beats_node(T v, std::uint64_t prio)
            : val(v), sum(SumT(v)), max1(v), max2(NEG_INF), min1(v), min2(POS_INF), priority(prio) {
            assert(NEG_INF < v && v < POS_INF);
        }
    };
} // namespace detail

/**
 * Segment Tree Beats 対応 Implicit Treap (動的配列 + 区間 chmin/chmax/add/assign + sum/min/max)
 *
 * - 区間更新: chmin / chmax / add / assign (+ all_* 版)
 * - 区間取得: sum / min / max / prod (+ all_* 版)
 * - 配列操作・イテレータ・二分探索 (max_right / min_left / lower_bound / upper_bound) は implicit_treap と共通
 *
 * 注意: 要素値は (NEG_INF, POS_INF) の開区間内に収まる前提。空区間の min は POS_INF、max は NEG_INF、sum は 0。
 */
template<std::signed_integral T = long long, class SumT = std::conditional_t<(sizeof(T) < sizeof(long long)), long long, T>>
struct implicit_treap_beats : detail::treap_base<
            implicit_treap_beats<T, SumT>, T, detail::beats_node<T, SumT>, true, detail::beats_summary<T, SumT>
        > {
    static constexpr T NEG_INF = std::numeric_limits < T > ::min(), POS_INF = std::numeric_limits < T > ::max();
    using summary = detail::beats_summary<T, SumT>;

private:
    using node = detail::beats_node<T, SumT>;
    using base = detail::treap_base<implicit_treap_beats, T, node, true, summary>;
    friend base;
    using base::nodes;
    using base::root;

    static void validate_val(T v) { assert(NEG_INF < v && v < POS_INF); }
    static summary agg_e() { return summary::identity(); }
    static summary agg_op(const summary &a, const summary &b) { return summary::merge(a, b); }

    summary node_agg(int u) const {
        const node &nd = nodes[u];
        return {nd.sum, nd.min1, nd.max1, nd.cnt};
    }

    static summary val_agg(T v) { return summary::from_value(v); }

    void apply_rev_node(int u) const { if (u != -1 && (nodes[u].l != -1 || nodes[u].r != -1)) nodes[u].rev = !nodes[u].rev; }

    void apply_assign(int u, T x) const {
        if (u == -1) return;
        node &nd = nodes[u];
        nd.val = nd.max1 = nd.min1 = x;
        nd.sum = SumT(x) * nd.cnt;
        nd.max2 = NEG_INF;
        nd.min2 = POS_INF;
        nd.max_c = nd.min_c = nd.cnt;
        nd.lazy_add = 0;
    }

    void apply_add(int u, T x) const {
        if (u == -1 || x == 0) return;
        node &nd = nodes[u];
        nd.val += x;
        nd.sum += SumT(x) * nd.cnt;
        nd.max1 += x;
        if (nd.max2 != NEG_INF) nd.max2 += x;
        nd.min1 += x;
        if (nd.min2 != POS_INF) nd.min2 += x;
        if (nd.l != -1 || nd.r != -1) nd.lazy_add += x;
    }

    void apply_chmin(int u, T x) const {
        node &nd = nodes[u];
        if (nd.max1 <= x) return;
        assert(nd.max2 < x);
        nd.sum += (SumT(x) - SumT(nd.max1)) * nd.max_c;
        if (nd.min1 == nd.max1) nd.min1 = x;
        else if (nd.min2 == nd.max1) nd.min2 = x;
        nd.max1 = x;
        nd.val = std::min(nd.val, x);
    }

    void apply_chmax(int u, T x) const {
        node &nd = nodes[u];
        if (nd.min1 >= x) return;
        assert(x < nd.min2);
        nd.sum += (SumT(x) - SumT(nd.min1)) * nd.min_c;
        if (nd.max1 == nd.min1) nd.max1 = x;
        else if (nd.max2 == nd.min1) nd.max2 = x;
        nd.min1 = x;
        nd.val = std::max(nd.val, x);
    }

    void push_node(int u) const {
        if (u == -1) return;
        node &nd = nodes[u];
        if (nd.rev) {
            std::swap(nd.l, nd.r);
            apply_rev_node(nd.l);
            apply_rev_node(nd.r);
            nd.rev = false;
        }
        if (nd.l == -1 && nd.r == -1) return;
        if (nd.max1 == nd.min1) {
            apply_assign(nd.l, nd.max1);
            apply_assign(nd.r, nd.max1);
            nd.lazy_add = 0;
            return;
        }
        if (nd.lazy_add != 0) {
            apply_add(nd.l, nd.lazy_add);
            apply_add(nd.r, nd.lazy_add);
            nd.lazy_add = 0;
        }
        for (int c: {nd.l, nd.r})
            if (c != -1) {
                if (nodes[c].max1 > nd.max1) apply_chmin(c, nd.max1);
                if (nodes[c].min1 < nd.min1) apply_chmax(c, nd.min1);
            }
    }

    void pull_node(int u) const {
        if (u == -1) return;
        node &nd = nodes[u];
        nd.cnt = 1;
        nd.sum = SumT(nd.val);
        nd.max1 = nd.min1 = nd.val;
        nd.max2 = NEG_INF;
        nd.min2 = POS_INF;
        nd.max_c = nd.min_c = 1;
        for (int ch: {nd.l, nd.r})
            if (ch != -1) {
                const node &c = nodes[ch];
                nd.cnt += c.cnt;
                nd.sum += c.sum;
                if (nd.max1 == c.max1) {
                    nd.max_c += c.max_c;
                    nd.max2 = std::max(nd.max2, c.max2);
                } else if (nd.max1 > c.max1) nd.max2 = std::max(nd.max2, c.max1);
                else {
                    nd.max2 = std::max(nd.max1, c.max2);
                    nd.max1 = c.max1;
                    nd.max_c = c.max_c;
                }
                if (nd.min1 == c.min1) {
                    nd.min_c += c.min_c;
                    nd.min2 = std::min(nd.min2, c.min2);
                } else if (nd.min1 < c.min1) nd.min2 = std::min(nd.min2, c.min1);
                else {
                    nd.min2 = std::min(nd.min1, c.min2);
                    nd.min1 = c.min1;
                    nd.min_c = c.min_c;
                }
            }
    }

public:
    implicit_treap_beats() = default;

    explicit implicit_treap_beats(int n, T val = 0) {
        assert(n >= 0);
        if (n) root = this->build_nodes(std::vector < T > (std::size_t(n), val));
    }

    explicit implicit_treap_beats(const std::vector<T> &v) { if (!v.empty()) root = this->build_nodes(v); }

    // 区間更新: chmin / chmax / add / assign
    void chmin(int l, int r, T x) {
        assert(0 <= l && l <= r && r <= this->size() && NEG_INF < x);
        this->range_dfs(root, l, r, [&](int u) { return nodes[u].max1 <= x; },
                        [&](int u) {
                            if (nodes[u].max2 >= x) return false;
                            apply_chmin(u, x);
                            return true;
                        },
                        [&](T &v) { v = std::min(v, x); });
    }

    void all_chmin(T x) { chmin(0, this->size(), x); }

    void chmax(int l, int r, T x) {
        assert(0 <= l && l <= r && r <= this->size() && x < POS_INF);
        this->range_dfs(root, l, r, [&](int u) { return nodes[u].min1 >= x; },
                        [&](int u) {
                            if (nodes[u].min2 <= x) return false;
                            apply_chmax(u, x);
                            return true;
                        },
                        [&](T &v) { v = std::max(v, x); });
    }

    void all_chmax(T x) { chmax(0, this->size(), x); }

    void add(int l, int r, T x) {
        assert(0 <= l && l <= r && r <= this->size());
        if (l == r || x == 0) return;
        if (l == 0 && r == this->size()) {
            apply_add(root, x);
            return;
        }
        this->range_dfs(root, l, r, [](int) { return false; }, [&](int u) {
                            apply_add(u, x);
                            return true;
                        }, [&](T &v) { v += x; });
    }

    void all_add(T x) { if (root != -1 && x != 0) apply_add(root, x); }

    void assign(int l, int r, T x) {
        assert(0 <= l && l <= r && r <= this->size() && NEG_INF < x && x < POS_INF);
        if (l == r) return;
        if (l == 0 && r == this->size()) {
            apply_assign(root, x);
            return;
        }
        this->range_dfs(root, l, r, [](int) { return false; }, [&](int u) {
                            apply_assign(u, x);
                            return true;
                        }, [&](T &v) { v = x; });
    }

    void all_assign(T x) {
        assert(NEG_INF < x && x < POS_INF);
        if (root != -1) apply_assign(root, x);
    }

    // 区間集約取得: sum / min / max
    [[nodiscard]] SumT sum(int l, int r) const { return this->prod(l, r).sum; }
    [[nodiscard]] T min(int l, int r) const { return this->prod(l, r).min; }
    [[nodiscard]] T max(int l, int r) const { return this->prod(l, r).max; }
    [[nodiscard]] SumT all_sum() const { return root == -1 ? SumT{0} : nodes[root].sum; }
    [[nodiscard]] T all_min() const { return root == -1 ? POS_INF : nodes[root].min1; }
    [[nodiscard]] T all_max() const { return root == -1 ? NEG_INF : nodes[root].max1; }
};
