#pragma once
#include <algorithm>
#include <array>
#include <cassert>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iosfwd>
#include <iterator>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

#include "../typings.hpp"

namespace detail {
    struct implicit_treap_default_tag {};
    struct implicit_treap_empty {};
}

/**
 * 反転・モノイド集約対応 Implicit Treap (配列ライクな乱択平衡二分探索木)
 *
 * 以下の 2 通りのテンプレート指定に対応します:
 * 1. implicit_treap<S>:
 *    動的配列 (insert / erase / reverse / rotate / get / set / lower_bound / upper_bound)
 * 2. implicit_treap<S, op, e>:
 *    モノイド区間積 + 木上二分探索 (prod / all_prod / max_right / min_left)
 *
 * op(a, b) は結合的かつ非可換でも利用可能 (反転時は要素列の並びのみ反転し、各ノードに正順・逆順集約を保持)
 *
 * 構築 / to_vector: O(N)、all_prod / 全区間 reverse: O(1)、その他の基本操作: 期待 O(log N)
 */
template<
    class S,
    auto op = detail::implicit_treap_default_tag{},
    auto e = detail::implicit_treap_default_tag{}
>
struct implicit_treap {
    static constexpr bool has_monoid = !std::is_same_v<decltype(op), detail::implicit_treap_default_tag>;
    static constexpr bool has_e = !std::is_same_v<decltype(e), detail::implicit_treap_default_tag>;

    static_assert(has_monoid == has_e, "implicit_treap: both op and e must be provided together");
    static_assert([] {
        if constexpr (has_monoid) {
            return std::is_invocable_r_v<S, decltype(op), S, S> && std::is_invocable_r_v<S, decltype(e)>;
        }
        return true;
    }(), "implicit_treap: op must be invocable as S(S, S) and e as S()");

private:
    using acc_storage_t = std::conditional_t<has_monoid, S, detail::implicit_treap_empty>;

    static acc_storage_t make_acc(const S &v) {
        if constexpr (has_monoid) return v;
        else return {};
    }

    struct node {
        S val;
        [[no_unique_address]] acc_storage_t acc;
        [[no_unique_address]] acc_storage_t rev_acc;
        std::uint64_t priority;
        int l = -1, r = -1, cnt = 1;
        bool rev = false;

        node(S v, std::uint64_t prio)
            : val(std::move(v)), acc(make_acc(val)), rev_acc(make_acc(val)), priority(prio) {}
    };

    mutable std::vector<node> nodes;
    std::vector<int> free_list;
    mutable int root = -1;
    mutable std::uint64_t rng_state = 0x9e3779b97f4a7c15ULL;

    std::uint64_t next_priority() const {
        std::uint64_t z = (rng_state += 0x9e3779b97f4a7c15ULL);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31);
    }

    int cnt(int u) const { return u == -1 ? 0 : nodes[u].cnt; }

    int alloc_node(S val) {
        const std::uint64_t prio = next_priority();
        if (!free_list.empty()) {
            const int nid = free_list.back();
            free_list.pop_back();
            nodes[nid] = node(std::move(val), prio);
            return nid;
        }
        const int nid = static_cast<int>(nodes.size());
        nodes.emplace_back(std::move(val), prio);
        return nid;
    }

    void free_node(int u) {
        if (u == -1) return;
        nodes[u].l = nodes[u].r = -1;
        free_list.push_back(u);
    }

    void free_subtree(int u) {
        if (u == -1) return;
        std::vector<int> st{u};
        while (!st.empty()) {
            const int cur = st.back();
            st.pop_back();
            if (nodes[cur].l != -1) st.push_back(nodes[cur].l);
            if (nodes[cur].r != -1) st.push_back(nodes[cur].r);
            free_node(cur);
        }
    }

    void apply_rev(int u) const {
        if (u == -1) return;
        node &nd = nodes[u];
        if (nd.l == -1 && nd.r == -1) return;
        nd.rev = !nd.rev;
        if constexpr (has_monoid) std::swap(nd.acc, nd.rev_acc);
    }

    void push(int u) const {
        if (u == -1 || !nodes[u].rev) return;
        node &nd = nodes[u];
        std::swap(nd.l, nd.r);
        apply_rev(nd.l);
        apply_rev(nd.r);
        nd.rev = false;
    }

    void pull(int u) const {
        if (u == -1) return;
        node &nd = nodes[u];
        nd.cnt = 1 + cnt(nd.l) + cnt(nd.r);
        if constexpr (has_monoid) {
            S fwd = nd.val, bwd = nd.val;
            if (nd.l != -1) {
                fwd = std::invoke(op, nodes[nd.l].acc, fwd);
                bwd = std::invoke(op, bwd, nodes[nd.l].rev_acc);
            }
            if (nd.r != -1) {
                fwd = std::invoke(op, fwd, nodes[nd.r].acc);
                bwd = std::invoke(op, nodes[nd.r].rev_acc, bwd);
            }
            nd.acc = std::move(fwd);
            nd.rev_acc = std::move(bwd);
        }
    }

    // u の部分木を先頭 k 個と残りに分割する
    std::pair<int, int> split(int u, int k) const {
        if (u == -1) return {-1, -1};
        if (k <= 0) return {-1, u};
        if (k >= nodes[u].cnt) return {u, -1};
        push(u);
        const int left_cnt = cnt(nodes[u].l);
        if (k <= left_cnt) {
            auto [l_l, lr] = split(nodes[u].l, k);
            nodes[u].l = lr;
            pull(u);
            return {l_l, u};
        }
        auto [rl, rr] = split(nodes[u].r, k - left_cnt - 1);
        nodes[u].r = rl;
        pull(u);
        return {u, rr};
    }

    int merge(int l, int r) const {
        if (l == -1) return r;
        if (r == -1) return l;
        if (nodes[l].priority > nodes[r].priority) {
            push(l);
            nodes[l].r = merge(nodes[l].r, r);
            pull(l);
            return l;
        }
        push(r);
        nodes[r].l = merge(l, nodes[r].l);
        pull(r);
        return r;
    }

    // Cartesian tree の単調スタックで O(N) 構築
    int build_nodes(const std::vector<S> &v) {
        const std::size_t n = v.size();
        if (n == 0) return -1;
        const std::size_t need = n > free_list.size() ? n - free_list.size() : 0;
        if (nodes.size() + need > nodes.capacity()) nodes.reserve(nodes.size() + need);
        std::vector<int> st;
        st.reserve(n);
        for (const S &x : v) {
            const int nid = alloc_node(x);
            int last = -1;
            while (!st.empty() && nodes[st.back()].priority < nodes[nid].priority) {
                last = st.back();
                st.pop_back();
                pull(last);
            }
            nodes[nid].l = last;
            if (!st.empty()) nodes[st.back()].r = nid;
            st.push_back(nid);
        }
        int tree_root = -1;
        while (!st.empty()) {
            tree_root = st.back();
            st.pop_back();
            pull(tree_root);
        }
        return tree_root;
    }

    template<class Fn>
    void update_dfs(int u, int p, Fn &fn) requires has_monoid {
        push(u);
        const int left_cnt = cnt(nodes[u].l);
        if (p < left_cnt) update_dfs(nodes[u].l, p, fn);
        else if (p == left_cnt) std::invoke(fn, nodes[u].val);
        else update_dfs(nodes[u].r, p - left_cnt - 1, fn);
        pull(u);
    }

    int insert_dfs(int u, int p, int nid) requires has_monoid {
        if (u == -1) return nid;
        if (nodes[nid].priority > nodes[u].priority) {
            auto [t1, t2] = split(u, p);
            nodes[nid].l = t1;
            nodes[nid].r = t2;
            pull(nid);
            return nid;
        }
        push(u);
        const int left_cnt = cnt(nodes[u].l);
        if (p <= left_cnt) nodes[u].l = insert_dfs(nodes[u].l, p, nid);
        else nodes[u].r = insert_dfs(nodes[u].r, p - left_cnt - 1, nid);
        pull(u);
        return u;
    }

    S prod_dfs(int u, int l, int r) const requires has_monoid {
        if (u == -1 || l >= r) return std::invoke(e);
        if (l == 0 && r == nodes[u].cnt) return nodes[u].acc;
        push(u);
        const int left_cnt = cnt(nodes[u].l);
        if (r <= left_cnt) return prod_dfs(nodes[u].l, l, r);
        if (l > left_cnt) return prod_dfs(nodes[u].r, l - left_cnt - 1, r - left_cnt - 1);
        S res = nodes[u].val;
        if (l < left_cnt) res = std::invoke(op, prod_dfs(nodes[u].l, l, left_cnt), res);
        if (r > left_cnt + 1) res = std::invoke(op, res, prod_dfs(nodes[u].r, 0, r - left_cnt - 1));
        return res;
    }

    template<bool Right, class Pred>
    int search_bound(int pos, Pred &pred) const requires has_monoid {
        const int n = size();
        assert(0 <= pos && pos <= n);
        assert(std::invoke(pred, std::invoke(e)));
        if (Right ? pos == n : pos == 0) return pos;
        auto [t1, t2] = split(root, pos);
        const int sub = Right ? t2 : t1;
        int len = 0;
        if (std::invoke(pred, nodes[sub].acc)) {
            len = nodes[sub].cnt;
        } else {
            auto combine = [](const S &a, const S &b) {
                return Right ? std::invoke(op, a, b) : std::invoke(op, b, a);
            };
            int cur = sub;
            S acc = std::invoke(e);
            while (cur != -1) {
                push(cur);
                const int ch = Right ? nodes[cur].l : nodes[cur].r;
                if (ch != -1) {
                    S nxt = combine(acc, nodes[ch].acc);
                    if (!std::invoke(pred, nxt)) { cur = ch; continue; }
                    acc = std::move(nxt);
                    len += nodes[ch].cnt;
                }
                S nxt = combine(acc, nodes[cur].val);
                if (!std::invoke(pred, nxt)) break;
                acc = std::move(nxt);
                ++len;
                cur = Right ? nodes[cur].r : nodes[cur].l;
            }
        }
        root = merge(t1, t2);
        return Right ? pos + len : pos - len;
    }

    template<bool Upper, class Key, class Compare>
    int bound_subtree(int u, const Key &key, Compare &comp) const {
        int cur = u, res = 0;
        while (cur != -1) {
            push(cur);
            bool go_left;
            if constexpr (Upper) go_left = std::invoke(comp, key, nodes[cur].val);
            else go_left = !std::invoke(comp, nodes[cur].val, key);
            if (go_left) {
                cur = nodes[cur].l;
            } else {
                res += cnt(nodes[cur].l) + 1;
                cur = nodes[cur].r;
            }
        }
        return res;
    }

    template<bool Upper, class Key, class Compare>
    int bound_range(int l, int r, const Key &key, Compare &comp) const {
        assert(0 <= l && l <= r && r <= size());
        if (l == r) return l;
        if (l == 0 && r == size()) return bound_subtree<Upper>(root, key, comp);
        auto [t1, t23] = split(root, l);
        auto [t2, t3] = split(t23, r - l);
        const int res = l + bound_subtree<Upper>(t2, key, comp);
        root = merge(t1, merge(t2, t3));
        return res;
    }

    int find_node(int p) const {
        assert(0 <= p && p < size());
        int cur = root;
        while (true) {
            push(cur);
            const int left_cnt = cnt(nodes[cur].l);
            if (p < left_cnt) cur = nodes[cur].l;
            else if (p == left_cnt) return cur;
            else { p -= left_cnt + 1; cur = nodes[cur].r; }
        }
    }

    const S &get_ref(int p) const { return nodes[find_node(p)].val; }
    S &get_mut_ref(int p) requires (!has_monoid) { return nodes[find_node(p)].val; }

public:
    struct arrow_proxy {
    private:
        implicit_treap *tree;
        std::array<int, 64> fixed_path{};
        int fixed_len = 0, target = -1;
        std::vector<int> extra_path;

        friend struct implicit_treap;

        arrow_proxy(implicit_treap *t, int p) : tree(t) {
            assert(tree != nullptr && 0 <= p && p < tree->size());
            int cur = tree->root;
            while (true) {
                tree->push(cur);
                if (fixed_len < 64) fixed_path[static_cast<std::size_t>(fixed_len++)] = cur;
                else extra_path.push_back(cur);
                const int left_cnt = tree->cnt(tree->nodes[cur].l);
                if (p < left_cnt) cur = tree->nodes[cur].l;
                else if (p == left_cnt) { target = cur; break; }
                else { p -= left_cnt + 1; cur = tree->nodes[cur].r; }
            }
        }

    public:
        arrow_proxy(const arrow_proxy &) = delete;
        arrow_proxy &operator=(const arrow_proxy &) = delete;

        ~arrow_proxy() {
            for (int i = static_cast<int>(extra_path.size()) - 1; i >= 0; --i) tree->pull(extra_path[static_cast<std::size_t>(i)]);
            for (int i = fixed_len - 1; i >= 0; --i) tree->pull(fixed_path[static_cast<std::size_t>(i)]);
        }

        [[nodiscard]] S *operator->() const { return &tree->nodes[target].val; }
    };

    struct reference_proxy {
    private:
        implicit_treap *tree;
        int idx;

        friend struct implicit_treap;

        reference_proxy(implicit_treap *t, int i) : tree(t), idx(i) {}

        template<class Fn, class T>
        const reference_proxy &apply_bin(Fn fn, const T &rhs) const {
            if constexpr (std::same_as<std::remove_cvref_t<T>, reference_proxy>) {
                S v = static_cast<S>(rhs);
                tree->update(idx, [&](S &cur) { fn(cur, v); });
            } else {
                tree->update(idx, [&](S &cur) { fn(cur, rhs); });
            }
            return *this;
        }

    public:
        reference_proxy(const reference_proxy &) = default;

        operator S() const { return tree->get_ref(idx); }
        reference_proxy &operator=(const reference_proxy &o) { tree->set(idx, o.tree->get_ref(o.idx)); return *this; }
        const reference_proxy &operator=(const reference_proxy &o) const { tree->set(idx, o.tree->get_ref(o.idx)); return *this; }
        const reference_proxy &operator=(S val) const { tree->set(idx, std::move(val)); return *this; }

#define IMPLICIT_TREAP_PROXY_OP(OP)                                                                \
        template<class T> requires requires(S &a, const T &b) { a OP b; }                          \
        const reference_proxy &operator OP(const T &rhs) const {                                   \
            return apply_bin([](S &a, const auto &b) { a OP b; }, rhs);                            \
        }
        IMPLICIT_TREAP_PROXY_OP(+=) IMPLICIT_TREAP_PROXY_OP(-=) IMPLICIT_TREAP_PROXY_OP(*=)
        IMPLICIT_TREAP_PROXY_OP(/=) IMPLICIT_TREAP_PROXY_OP(%=) IMPLICIT_TREAP_PROXY_OP(&=)
        IMPLICIT_TREAP_PROXY_OP(|=) IMPLICIT_TREAP_PROXY_OP(^=) IMPLICIT_TREAP_PROXY_OP(<<=)
        IMPLICIT_TREAP_PROXY_OP(>>=)
#undef IMPLICIT_TREAP_PROXY_OP

        const reference_proxy &operator++() const requires requires(S &c) { ++c; } { tree->update(idx, [](S &c) { ++c; }); return *this; }
        S operator++(int) const requires requires(S &c) { c++; } { std::optional<S> old; tree->update(idx, [&](S &c) { old.emplace(c++); }); return std::move(*old); }
        const reference_proxy &operator--() const requires requires(S &c) { --c; } { tree->update(idx, [](S &c) { --c; }); return *this; }
        S operator--(int) const requires requires(S &c) { c--; } { std::optional<S> old; tree->update(idx, [&](S &c) { old.emplace(c--); }); return std::move(*old); }

        friend void swap(reference_proxy a, reference_proxy b) {
            if (a.tree == b.tree && a.idx == b.idx) return;
            S va = a.tree->get_ref(a.idx), vb = b.tree->get_ref(b.idx);
            a.tree->set(a.idx, std::move(vb));
            b.tree->set(b.idx, std::move(va));
        }

        [[nodiscard]] friend bool operator==(const reference_proxy &a, const reference_proxy &b)
            requires requires(const S &x, const S &y) { { x == y } -> std::convertible_to<bool>; } { return static_cast<S>(a) == static_cast<S>(b); }
        template<class T>
            requires (!std::same_as<std::remove_cvref_t<T>, reference_proxy> && requires(const S &x, const T &y) { { x == y } -> std::convertible_to<bool>; })
        [[nodiscard]] friend bool operator==(const reference_proxy &a, const T &b) { return static_cast<S>(a) == b; }

        [[nodiscard]] friend auto operator<=>(const reference_proxy &a, const reference_proxy &b)
            requires requires(const S &x, const S &y) { x <=> y; } { return static_cast<S>(a) <=> static_cast<S>(b); }
        template<class T>
            requires (!std::same_as<std::remove_cvref_t<T>, reference_proxy> && requires(const S &x, const T &y) { x <=> y; })
        [[nodiscard]] friend auto operator<=>(const reference_proxy &a, const T &b) { return static_cast<S>(a) <=> b; }

#define IMPLICIT_TREAP_PROXY_REL(OP)                                                                                                  \
        [[nodiscard]] friend bool operator OP(const reference_proxy &a, const reference_proxy &b)                                     \
            requires (!requires(const S &x, const S &y) { x <=> y; } && requires(const S &x, const S &y) { { x OP y } -> std::convertible_to<bool>; }) { return static_cast<S>(a) OP static_cast<S>(b); } \
        template<class T>                                                                                                             \
            requires (!std::same_as<std::remove_cvref_t<T>, reference_proxy> && !requires(const S &x, const T &y) { x <=> y; } && requires(const S &x, const T &y) { { x OP y } -> std::convertible_to<bool>; }) \
        [[nodiscard]] friend bool operator OP(const reference_proxy &a, const T &b) { return static_cast<S>(a) OP b; }                \
        template<class T>                                                                                                             \
            requires (!std::same_as<std::remove_cvref_t<T>, reference_proxy> && !requires(const T &x, const S &y) { x <=> y; } && requires(const T &x, const S &y) { { x OP y } -> std::convertible_to<bool>; }) \
        [[nodiscard]] friend bool operator OP(const T &a, const reference_proxy &b) { return a OP static_cast<S>(b); }
        IMPLICIT_TREAP_PROXY_REL(<) IMPLICIT_TREAP_PROXY_REL(<=)
        IMPLICIT_TREAP_PROXY_REL(>) IMPLICIT_TREAP_PROXY_REL(>=)
#undef IMPLICIT_TREAP_PROXY_REL

        template<class CharT, class Traits>
            requires requires(std::basic_ostream<CharT, Traits> &os, const S &s) { os << s; }
        friend std::basic_ostream<CharT, Traits> &operator<<(std::basic_ostream<CharT, Traits> &os, const reference_proxy &p) {
            return os << static_cast<S>(p);
        }
    };

    using value_type = S;
    using reference = std::conditional_t<has_monoid, reference_proxy, S &>;
    using const_reference = const S &;

    template<bool IsConst>
    struct iter_base {
        using iterator_concept = std::random_access_iterator_tag;
        using iterator_category = std::random_access_iterator_tag;
        using value_type = S;
        using difference_type = std::ptrdiff_t;
        using pointer = std::conditional_t<IsConst, const S *, std::conditional_t<has_monoid, arrow_proxy, S *>>;
        using reference = std::conditional_t<IsConst, const S &, std::conditional_t<has_monoid, reference_proxy, S &>>;

    private:
        using tree_ptr = std::conditional_t<IsConst, const implicit_treap *, implicit_treap *>;
        tree_ptr tree = nullptr;
        int idx = 0;

        friend struct implicit_treap;
        friend struct iter_base<!IsConst>;

        iter_base(tree_ptr t, int i) : tree(t), idx(i) {}

    public:
        iter_base() = default;
        template<bool C> requires (IsConst && !C)
        iter_base(const iter_base<C> &o) : tree(o.tree), idx(o.idx) {}

        [[nodiscard]] reference operator*() const {
            assert(tree != nullptr);
            if constexpr (IsConst) return tree->get_ref(idx);
            else return (*tree)[idx];
        }

        [[nodiscard]] pointer operator->() const {
            assert(tree != nullptr);
            if constexpr (IsConst) return &tree->get_ref(idx);
            else if constexpr (has_monoid) return arrow_proxy(tree, idx);
            else return &tree->get_mut_ref(idx);
        }

        [[nodiscard]] reference operator[](difference_type n) const {
            assert(tree != nullptr);
            const int target = idx + static_cast<int>(n);
            if constexpr (IsConst) return tree->get_ref(target);
            else return (*tree)[target];
        }

        iter_base &operator++() { ++idx; return *this; }
        iter_base operator++(int) { iter_base t = *this; ++idx; return t; }
        iter_base &operator--() { --idx; return *this; }
        iter_base operator--(int) { iter_base t = *this; --idx; return t; }
        iter_base &operator+=(difference_type n) { idx += static_cast<int>(n); return *this; }
        iter_base &operator-=(difference_type n) { idx -= static_cast<int>(n); return *this; }

        [[nodiscard]] friend iter_base operator+(iter_base it, difference_type n) { return it += n; }
        [[nodiscard]] friend iter_base operator+(difference_type n, iter_base it) { return it += n; }
        [[nodiscard]] friend iter_base operator-(iter_base it, difference_type n) { return it -= n; }
        [[nodiscard]] friend difference_type operator-(const iter_base &a, const iter_base &b) {
            assert(a.tree == b.tree);
            return static_cast<difference_type>(a.idx) - static_cast<difference_type>(b.idx);
        }
        [[nodiscard]] friend bool operator==(const iter_base &a, const iter_base &b) { return a.tree == b.tree && a.idx == b.idx; }
        [[nodiscard]] friend auto operator<=>(const iter_base &a, const iter_base &b) { assert(a.tree == b.tree); return a.idx <=> b.idx; }
    };

    using iterator = iter_base<false>;
    using const_iterator = iter_base<true>;

    implicit_treap() = default;

    explicit implicit_treap(int n) requires (has_monoid || std::default_initializable<S>) {
        assert(n >= 0);
        if (n == 0) return;
        std::vector<S> init;
        if constexpr (has_monoid) {
            init.reserve(static_cast<std::size_t>(n));
            for (int i = 0; i < n; ++i) init.push_back(std::invoke(e));
        } else {
            init.resize(static_cast<std::size_t>(n));
        }
        root = build_nodes(init);
    }

    explicit implicit_treap(int n, const S &val) {
        assert(n >= 0);
        if (n > 0) root = build_nodes(std::vector<S>(static_cast<std::size_t>(n), val));
    }

    explicit implicit_treap(const std::vector<S> &v) {
        if (!v.empty()) root = build_nodes(v);
    }

    [[nodiscard]] int size() const { return cnt(root); }
    [[nodiscard]] bool empty() const { return root == -1; }
    [[nodiscard]] iterator begin() { return iterator(this, 0); }
    [[nodiscard]] iterator end() { return iterator(this, size()); }
    [[nodiscard]] const_iterator begin() const { return const_iterator(this, 0); }
    [[nodiscard]] const_iterator end() const { return const_iterator(this, size()); }
    [[nodiscard]] const_iterator cbegin() const { return const_iterator(this, 0); }
    [[nodiscard]] const_iterator cend() const { return const_iterator(this, size()); }
    void reserve(std::size_t n) { nodes.reserve(n); }
    void clear() { nodes.clear(); free_list.clear(); root = -1; }

    // 位置 p の要素を取得: 期待 O(log N)
    [[nodiscard]] S get(int p) const { return get_ref(p); }

    [[nodiscard]] reference operator[](int p) {
        if constexpr (has_monoid) {
            assert(0 <= p && p < size());
            return reference_proxy(this, p);
        } else {
            return get_mut_ref(p);
        }
    }

    [[nodiscard]] const_reference operator[](int p) const { return get_ref(p); }
    [[nodiscard]] reference front() { return (*this)[0]; }
    [[nodiscard]] const_reference front() const { return get_ref(0); }
    [[nodiscard]] reference back() { return (*this)[size() - 1]; }
    [[nodiscard]] const_reference back() const { return get_ref(size() - 1); }

    // 位置 p の要素を val に書き換え: 期待 O(log N)
    void set(int p, S val) {
        update(p, [&](S &cur) { cur = std::move(val); });
    }

    // 位置 p の要素をコールバック fn(S &) で 1 パス書き換え: 期待 O(log N)
    template<class Fn>
        requires std::invocable<Fn&, S&>
    void update(int p, Fn &&fn) {
        assert(0 <= p && p < size());
        if constexpr (has_monoid) update_dfs(root, p, fn);
        else std::invoke(fn, nodes[find_node(p)].val);
    }

    // 位置 p の直前に val を挿入 (0 <= p <= size()): 期待 O(log N)
    void insert(int p, S val) {
        assert(0 <= p && p <= size());
        const int nid = alloc_node(std::move(val));
        if constexpr (has_monoid) {
            root = insert_dfs(root, p, nid);
        } else {
            const std::uint64_t prio = nodes[nid].priority;
            int *link = &root;
            while (true) {
                const int cur = *link;
                if (cur == -1 || prio > nodes[cur].priority) {
                    if (cur != -1) {
                        auto [t1, t2] = split(cur, p);
                        nodes[nid].l = t1;
                        nodes[nid].r = t2;
                        pull(nid);
                    }
                    *link = nid;
                    return;
                }
                push(cur);
                ++nodes[cur].cnt;
                const int left_cnt = cnt(nodes[cur].l);
                if (p <= left_cnt) link = &nodes[cur].l;
                else { p -= left_cnt + 1; link = &nodes[cur].r; }
            }
        }
    }

    // 位置 p の直前に列 v を一括挿入: 期待 O(|v| + log N)
    void insert_range(int p, const std::vector<S> &v) {
        assert(0 <= p && p <= size());
        if (v.empty()) return;
        const int mid = build_nodes(v);
        auto [t1, t2] = split(root, p);
        root = merge(merge(t1, mid), t2);
    }

    void push_back(S val) { const int nid = alloc_node(std::move(val)); root = merge(root, nid); }
    void push_front(S val) { const int nid = alloc_node(std::move(val)); root = merge(nid, root); }

    // 位置 p の要素を削除して返す: 期待 O(log N)
    S erase(int p) {
        assert(0 <= p && p < size());
        auto [t1, t23] = split(root, p);
        auto [t2, t3] = split(t23, 1);
        S val = std::move(nodes[t2].val);
        free_node(t2);
        root = merge(t1, t3);
        return val;
    }

    // 区間 [l, r) を一括削除: 期待 O((r - l) + log N)
    void erase_range(int l, int r) {
        assert(0 <= l && l <= r && r <= size());
        if (l == r) return;
        auto [t1, t23] = split(root, l);
        auto [t2, t3] = split(t23, r - l);
        free_subtree(t2);
        root = merge(t1, t3);
    }

    S pop_back() { return erase(size() - 1); }
    S pop_front() { return erase(0); }

    // 区間 [l, r) を反転: 期待 O(log N) (全区間は O(1))
    void reverse(int l, int r) const {
        assert(0 <= l && l <= r && r <= size());
        if (r - l <= 1) return;
        if (l == 0 && r == size()) { apply_rev(root); return; }
        auto [t1, t23] = split(root, l);
        auto [t2, t3] = split(t23, r - l);
        apply_rev(t2);
        root = merge(t1, merge(t2, t3));
    }

    // 列全体を反転: O(1)
    void reverse() const { apply_rev(root); }

    // 区間 [l, r) の先頭が m になるよう左巡回シフト (std::rotate 互換): 期待 O(log N)
    void rotate(int l, int m, int r) const {
        assert(0 <= l && l <= m && m <= r && r <= size());
        if (l == m || m == r) return;
        auto [t1, t234] = split(root, l);
        auto [t2, t34] = split(t234, m - l);
        auto [t3, t4] = split(t34, r - m);
        root = merge(merge(t1, t3), merge(t2, t4));
    }

    // 区間 [l, r) のモノイド積を取得: 期待 O(log N) (全区間・空区間は O(1))
    [[nodiscard]] S prod(int l, int r) const requires has_monoid {
        assert(0 <= l && l <= r && r <= size());
        if (l == r) return std::invoke(e);
        if (l == 0 && r == size()) return nodes[root].acc;
        return prod_dfs(root, l, r);
    }

    // 列全体のモノイド積を取得: O(1)
    [[nodiscard]] S all_prod() const requires has_monoid { return root == -1 ? std::invoke(e) : nodes[root].acc; }

    // pred(prod(l, r)) == true かつ (r == size() || !pred(prod(l, r + 1))) となる r を返す: 期待 O(log N)
    template<class Pred> requires (has_monoid && Predicate<Pred&, S>)
    [[nodiscard]] int max_right(int l, Pred &&pred) const { return search_bound<true>(l, pred); }
    template<auto pred> requires (has_monoid && Predicate<decltype(pred), S>)
    [[nodiscard]] int max_right(int l) const { return max_right(l, pred); }

    // pred(prod(l, r)) == true かつ (l == 0 || !pred(prod(l - 1, r))) となる l を返す: 期待 O(log N)
    template<class Pred> requires (has_monoid && Predicate<Pred&, S>)
    [[nodiscard]] int min_left(int r, Pred &&pred) const { return search_bound<false>(r, pred); }
    template<auto pred> requires (has_monoid && Predicate<decltype(pred), S>)
    [[nodiscard]] int min_left(int r) const { return min_left(r, pred); }

    // ソート済み列に対して !comp(a[i], key) となる最小の要素を指すイテレータ (存在しなければ end()): 期待 O(log N)
    template<class Key = S, class Compare = std::less<>> requires Predicate<Compare&, const S&, const Key&>
    [[nodiscard]] iterator lower_bound(const Key &key, Compare &&comp = {}) { return iterator(this, bound_subtree<false>(root, key, comp)); }
    template<class Key = S, class Compare = std::less<>> requires Predicate<Compare&, const S&, const Key&>
    [[nodiscard]] const_iterator lower_bound(const Key &key, Compare &&comp = {}) const { return const_iterator(this, bound_subtree<false>(root, key, comp)); }

    // ソート済み区間 [l, r) に対して !comp(a[i], key) となる最小の要素を指すイテレータ (存在しなければ begin() + r): 期待 O(log N)
    template<class Key = S, class Compare = std::less<>> requires Predicate<Compare&, const S&, const Key&>
    [[nodiscard]] iterator lower_bound(int l, int r, const Key &key, Compare &&comp = {}) { return iterator(this, bound_range<false>(l, r, key, comp)); }
    template<class Key = S, class Compare = std::less<>> requires Predicate<Compare&, const S&, const Key&>
    [[nodiscard]] const_iterator lower_bound(int l, int r, const Key &key, Compare &&comp = {}) const { return const_iterator(this, bound_range<false>(l, r, key, comp)); }

    // ソート済み列に対して comp(key, a[i]) となる最小の要素を指すイテレータ (存在しなければ end()): 期待 O(log N)
    template<class Key = S, class Compare = std::less<>> requires Predicate<Compare&, const Key&, const S&>
    [[nodiscard]] iterator upper_bound(const Key &key, Compare &&comp = {}) { return iterator(this, bound_subtree<true>(root, key, comp)); }
    template<class Key = S, class Compare = std::less<>> requires Predicate<Compare&, const Key&, const S&>
    [[nodiscard]] const_iterator upper_bound(const Key &key, Compare &&comp = {}) const { return const_iterator(this, bound_subtree<true>(root, key, comp)); }

    // ソート済み区間 [l, r) に対して comp(key, a[i]) となる最小の要素を指すイテレータ (存在しなければ begin() + r): 期待 O(log N)
    template<class Key = S, class Compare = std::less<>> requires Predicate<Compare&, const Key&, const S&>
    [[nodiscard]] iterator upper_bound(int l, int r, const Key &key, Compare &&comp = {}) { return iterator(this, bound_range<true>(l, r, key, comp)); }
    template<class Key = S, class Compare = std::less<>> requires Predicate<Compare&, const Key&, const S&>
    [[nodiscard]] const_iterator upper_bound(int l, int r, const Key &key, Compare &&comp = {}) const { return const_iterator(this, bound_range<true>(l, r, key, comp)); }

    // 現在の列を std::vector<S> として取り出す: O(N)
    [[nodiscard]] std::vector<S> to_vector() const {
        std::vector<S> res;
        res.reserve(static_cast<std::size_t>(size()));
        std::vector<int> st;
        int cur = root;
        while (cur != -1 || !st.empty()) {
            while (cur != -1) { push(cur); st.push_back(cur); cur = nodes[cur].l; }
            cur = st.back();
            st.pop_back();
            res.push_back(nodes[cur].val);
            cur = nodes[cur].r;
        }
        return res;
    }
};
