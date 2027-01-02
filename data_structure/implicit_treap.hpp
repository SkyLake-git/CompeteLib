#pragma once
#include <algorithm>
#include <cassert>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iosfwd>
#include <iterator>
#include <optional>
#include <random>
#include <ranges>
#include <variant>
#include <vector>

#include "../typings.hpp"

namespace detail {
    inline std::uint64_t treap_next_priority() {
        static thread_local std::mt19937_64 rng(0x9e3779b97f4a7c15ULL);
        return rng();
    }

    template<class Tree, class S>
    struct treap_arrow_proxy {
    private:
        Tree *tree;
        std::vector<int> path;
        friend Tree;
        template<class, class, bool, bool>
        friend struct treap_iterator;

        treap_arrow_proxy(Tree *t, int p) : tree(t) {
            assert(tree && 0 <= p && p < tree->size());
            path.reserve(32);
            for (int u = tree->root;;) {
                tree->push(u);
                path.push_back(u);
                int lc = tree->cnt(tree->nodes[u].l);
                if (p < lc) u = tree->nodes[u].l;
                else if (p == lc) break;
                else {
                    p -= lc + 1;
                    u = tree->nodes[u].r;
                }
            }
        }

    public:
        treap_arrow_proxy(const treap_arrow_proxy &) = delete;
        treap_arrow_proxy &operator=(const treap_arrow_proxy &) = delete;
        ~treap_arrow_proxy() { for (int u: path | std::views::reverse) tree->pull(u); }
        [[nodiscard]] S *operator->() const { return &tree->nodes[path.back()].val; }
    };

    template<class Tree, class S>
    struct treap_reference_proxy {
    private:
        Tree *tree;
        int idx;
        friend Tree;
        template<class T>
        static constexpr bool is_p = std::same_as<std::remove_cvref_t<T>, treap_reference_proxy>;

        template<class T>
        static decltype(auto) unwrap(const T &x) {
            if constexpr (is_p<T>) return static_cast<S>(x);
            else return (x);
        }

        treap_reference_proxy(Tree *t, int i) : tree(t), idx(i) {
        }

    public:
        treap_reference_proxy(const treap_reference_proxy &) = default;
        operator S() const { return tree->get_ref(idx); }

        treap_reference_proxy &operator=(const treap_reference_proxy &o) {
            tree->set(idx, o.tree->get_ref(o.idx));
            return *this;
        }

        const treap_reference_proxy &operator=(const treap_reference_proxy &o) const {
            tree->set(idx, o.tree->get_ref(o.idx));
            return *this;
        }

        const treap_reference_proxy &operator=(S v) const {
            tree->set(idx, std::move(v));
            return *this;
        }

#define _TP_OP(OP) template<class T> requires requires(S &a, const T &b) { a OP unwrap(b); } \
    const treap_reference_proxy &operator OP(const T &r) const { auto v = unwrap(r); tree->update(idx, [&](S &c) { c OP v; }); return *this; }
        _TP_OP(+=)
        _TP_OP(-=)
        _TP_OP(*=)
        _TP_OP(/=)
        _TP_OP(%=)
        _TP_OP(&=)
        _TP_OP(|=)
        _TP_OP(^=)
        _TP_OP(<<=)
        _TP_OP(>>=)
#undef _TP_OP

        const treap_reference_proxy &operator++() const requires requires(S &c) { ++c; } {
            tree->update(idx, [](S &c) { ++c; });
            return *this;
        }

        S operator++(int) const requires requires(S &c) { c++; } {
            std::optional<S> o;
            tree->update(idx, [&](S &c) { o.emplace(c++); });
            return std::move(*o);
        }

        const treap_reference_proxy &operator--() const requires requires(S &c) { --c; } {
            tree->update(idx, [](S &c) { --c; });
            return *this;
        }

        S operator--(int) const requires requires(S &c) { c--; } {
            std::optional<S> o;
            tree->update(idx, [&](S &c) { o.emplace(c--); });
            return std::move(*o);
        }

        friend void swap(treap_reference_proxy a, treap_reference_proxy b) {
            if (a.tree == b.tree && a.idx == b.idx) return;
            S va = a.tree->get_ref(a.idx), vb = b.tree->get_ref(b.idx);
            a.tree->set(a.idx, std::move(vb));
            b.tree->set(b.idx, std::move(va));
        }

        template<class T> requires requires(const S &x, const T &y) { { x == unwrap(y) } -> std::convertible_to<bool>; }
        [[nodiscard]] friend bool operator==(const treap_reference_proxy &a, const T &b) { return static_cast<S>(a) == unwrap(b); }

        template<class T> requires requires(const S &x, const T &y) { x <=> unwrap(y); }
        [[nodiscard]] friend auto operator<=>(const treap_reference_proxy &a, const T &b) { return static_cast<S>(a) <=> unwrap(b); }

#define _TP_REL(OP) template<class A, class B> requires ((is_p<A> || is_p<B>) && \
        !requires(const A &x, const B &y) { unwrap(x) <=> unwrap(y); } && \
        requires(const A &x, const B &y) { { unwrap(x) OP unwrap(y) } -> std::convertible_to<bool>; }) \
    [[nodiscard]] friend bool operator OP(const A &a, const B &b) { return unwrap(a) OP unwrap(b); }
        _TP_REL(<)
        _TP_REL(<=)
        _TP_REL(>)
        _TP_REL(>=)
#undef _TP_REL

        template<class Ch, class Tr> requires requires(std::basic_ostream<Ch, Tr> &os, const S &s) { os << s; }
        friend std::basic_ostream<Ch, Tr> &operator<<(std::basic_ostream<Ch, Tr> &os, const treap_reference_proxy &p) { return os << static_cast<S>(p); }
    };

    template<class Tree, class S, bool IsConst, bool HasProxy>
    struct treap_iterator {
        using iterator_concept = std::random_access_iterator_tag;
        using iterator_category = std::random_access_iterator_tag;
        using value_type = S;
        using difference_type = std::ptrdiff_t;
        using pointer = std::conditional_t<IsConst, const S *, std::conditional_t<HasProxy, treap_arrow_proxy<Tree, S>, S *>>;
        using reference = std::conditional_t<IsConst, const S&, std::conditional_t<HasProxy, treap_reference_proxy<Tree, S>, S&>>;

    private:
        using tree_ptr = std::conditional_t<IsConst, const Tree *, Tree *>;
        tree_ptr tree = nullptr;
        int idx = 0;
        friend Tree;
        friend struct treap_iterator<Tree, S, !IsConst, HasProxy>;

        treap_iterator(tree_ptr t, int i) : tree(t), idx(i) {
        }

    public:
        treap_iterator() = default;

        template<bool C> requires (IsConst && !C)
        treap_iterator(const treap_iterator<Tree, S, C, HasProxy> &o) : tree(o.tree), idx(o.idx) {
        }

        [[nodiscard]] reference operator*() const {
            assert(tree);
            return (*tree)[idx];
        }

        [[nodiscard]] pointer operator->() const {
            assert(tree);
            if constexpr (IsConst) return &tree->get_ref(idx);
            else if constexpr (HasProxy) return treap_arrow_proxy<Tree, S>(tree, idx);
            else return &tree->get_mut_ref(idx);
        }

        [[nodiscard]] reference operator[](difference_type n) const {
            assert(tree);
            return (*tree)[idx + int(n)];
        }

        treap_iterator &operator++() {
            ++idx;
            return *this;
        }

        treap_iterator operator++(int) {
            auto t = *this;
            ++idx;
            return t;
        }

        treap_iterator &operator--() {
            --idx;
            return *this;
        }

        treap_iterator operator--(int) {
            auto t = *this;
            --idx;
            return t;
        }

        treap_iterator &operator+=(difference_type n) {
            idx += int(n);
            return *this;
        }

        treap_iterator &operator-=(difference_type n) {
            idx -= int(n);
            return *this;
        }

        [[nodiscard]] friend treap_iterator operator+(treap_iterator it, difference_type n) { return it += n; }
        [[nodiscard]] friend treap_iterator operator+(difference_type n, treap_iterator it) { return it += n; }
        [[nodiscard]] friend treap_iterator operator-(treap_iterator it, difference_type n) { return it -= n; }

        [[nodiscard]] friend difference_type operator-(const treap_iterator &a, const treap_iterator &b) {
            assert(a.tree == b.tree);
            return difference_type(a.idx) - b.idx;
        }

        [[nodiscard]] friend bool operator==(const treap_iterator &a, const treap_iterator &b) { return a.tree == b.tree && a.idx == b.idx; }

        [[nodiscard]] friend auto operator<=>(const treap_iterator &a, const treap_iterator &b) {
            assert(a.tree == b.tree);
            return a.idx <=> b.idx;
        }
    };

    // implicit_treap / implicit_treap_beats で共有する CRTP 基底クラス
    template<class Derived, class S, class Node, bool HasProxy, class Agg = std::monostate>
    struct treap_base {
        static constexpr bool has_agg = !std::same_as<Agg, std::monostate>;
        using arrow_proxy = treap_arrow_proxy<treap_base, S>;
        using reference_proxy = treap_reference_proxy<treap_base, S>;
        using value_type = S;
        using reference = std::conditional_t<HasProxy, reference_proxy, S&>;
        using const_reference = const S&;
        using iterator = treap_iterator<treap_base, S, false, HasProxy>;
        using const_iterator = treap_iterator<treap_base, S, true, HasProxy>;

    protected:
        mutable std::vector<Node> nodes;
        std::vector<int> free_list;
        mutable int root = -1;

        friend struct treap_arrow_proxy<treap_base, S>;
        friend struct treap_reference_proxy<treap_base, S>;
        friend struct treap_iterator<treap_base, S, false, HasProxy>;
        friend struct treap_iterator<treap_base, S, true, HasProxy>;

        Derived &self() { return static_cast<Derived&>(*this); }
        const Derived &self() const { return static_cast<const Derived&>(*this); }
        int cnt(int u) const { return u == -1 ? 0 : nodes[u].cnt; }
        void push(int u) const { self().push_node(u); }
        void pull(int u) const { self().pull_node(u); }
        void apply_rev(int u) const { self().apply_rev_node(u); }

        int alloc_node(S val) {
            auto prio = treap_next_priority();
            if (!free_list.empty()) {
                int id = free_list.back();
                free_list.pop_back();
                nodes[id] = Node(std::move(val), prio);
                return id;
            }
            int id = int(nodes.size());
            nodes.emplace_back(std::move(val), prio);
            return id;
        }

        void free_node(int u) {
            if (u != -1) {
                nodes[u].l = nodes[u].r = -1;
                free_list.push_back(u);
            }
        }

        void free_subtree(int u) {
            if (u == -1) return;
            for (std::vector<int> st{u}; !st.empty();) {
                int c = st.back();
                st.pop_back();
                if (nodes[c].l != -1) st.push_back(nodes[c].l);
                if (nodes[c].r != -1) st.push_back(nodes[c].r);
                free_node(c);
            }
        }

        // u の部分木を先頭 k 個と残りに分割する
        std::pair<int, int> split(int u, int k) const {
            if (u == -1) return {-1, -1};
            if (k <= 0) return {-1, u};
            if (k >= nodes[u].cnt) return {u, -1};
            push(u);
            int lc = cnt(nodes[u].l);
            if (k <= lc) {
                auto [a, b] = split(nodes[u].l, k);
                nodes[u].l = b;
                pull(u);
                return {a, u};
            }
            auto [a, b] = split(nodes[u].r, k - lc - 1);
            nodes[u].r = a;
            pull(u);
            return {u, b};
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

        template<class Fn>
        decltype(auto) with_range(int l, int r, Fn &&fn) const {
            auto [t1, t23] = split(root, l);
            auto [t2, t3] = split(t23, r - l);
            if constexpr (std::is_void_v<decltype(fn(t2))>) {
                fn(t2);
                root = merge(t1, merge(t2, t3));
            } else {
                auto res = fn(t2);
                root = merge(t1, merge(t2, t3));
                return res;
            }
        }

        // Cartesian tree の単調スタックで O(N) 構築
        int build_nodes(const std::vector<S> &v) {
            std::size_t n = v.size();
            if (!n) return -1;
            nodes.reserve(nodes.size() + (n > free_list.size() ? n - free_list.size() : 0));
            std::vector<int> st;
            st.reserve(n);
            for (const S &x: v) {
                int id = alloc_node(x), last = -1;
                while (!st.empty() && nodes[st.back()].priority < nodes[id].priority) {
                    last = st.back();
                    st.pop_back();
                    pull(last);
                }
                nodes[id].l = last;
                if (!st.empty()) nodes[st.back()].r = id;
                st.push_back(id);
            }
            int r = -1;
            while (!st.empty()) {
                r = st.back();
                st.pop_back();
                pull(r);
            }
            return r;
        }

        template<class Fn>
        void update_dfs(int u, int p, Fn &fn) {
            push(u);
            int lc = cnt(nodes[u].l);
            if (p < lc) update_dfs(nodes[u].l, p, fn);
            else if (p == lc) {
                fn(nodes[u].val);
                if constexpr (requires(Derived &d, const S &v) { d.validate_val(v); }) self().validate_val(nodes[u].val);
            } else update_dfs(nodes[u].r, p - lc - 1, fn);
            pull(u);
        }

        int insert_dfs(int u, int p, int id) {
            if (u == -1) return id;
            if (nodes[id].priority > nodes[u].priority) {
                auto [t1, t2] = split(u, p);
                nodes[id].l = t1;
                nodes[id].r = t2;
                pull(id);
                return id;
            }
            push(u);
            int lc = cnt(nodes[u].l);
            if (p <= lc) nodes[u].l = insert_dfs(nodes[u].l, p, id);
            else nodes[u].r = insert_dfs(nodes[u].r, p - lc - 1, id);
            pull(u);
            return u;
        }

        template<class Brk, class Tag, class Val>
        void range_dfs(int u, int l, int r, Brk &&brk, Tag &&tag, Val &&on_val) {
            if (u == -1 || l >= r || brk(u)) return;
            if (l == 0 && r == nodes[u].cnt && tag(u)) return;
            push(u);
            int lc = cnt(nodes[u].l);
            if (l < lc) range_dfs(nodes[u].l, l, std::min(r, lc), brk, tag, on_val);
            if (l <= lc && lc < r) on_val(nodes[u].val);
            if (r > lc + 1) range_dfs(nodes[u].r, std::max(l - lc - 1, 0), r - lc - 1, brk, tag, on_val);
            pull(u);
        }

        Agg prod_dfs(int u, int l, int r) const requires has_agg {
            if (u == -1 || l >= r) return self().agg_e();
            if (l == 0 && r == nodes[u].cnt) return self().node_agg(u);
            push(u);
            int lc = cnt(nodes[u].l);
            if (r <= lc) return prod_dfs(nodes[u].l, l, r);
            if (l > lc) return prod_dfs(nodes[u].r, l - lc - 1, r - lc - 1);
            Agg res = self().val_agg(nodes[u].val);
            if (l < lc) res = self().agg_op(prod_dfs(nodes[u].l, l, lc), res);
            if (r > lc + 1) res = self().agg_op(res, prod_dfs(nodes[u].r, 0, r - lc - 1));
            return res;
        }

        template<bool Right, class Pred>
        int search_bound(int pos, Pred &pred) const requires has_agg {
            int n = size();
            assert(0 <= pos && pos <= n && pred(self().agg_e()));
            if (Right ? pos == n : pos == 0) return pos;
            auto [t1, t2] = split(root, pos);
            int sub = Right ? t2 : t1, len = 0;
            if (pred(self().node_agg(sub))) len = nodes[sub].cnt;
            else {
                auto comb = [&](const Agg &a, const Agg &b) { return Right ? self().agg_op(a, b) : self().agg_op(b, a); };
                Agg acc = self().agg_e();
                for (int u = sub; u != -1;) {
                    push(u);
                    if (int ch = Right ? nodes[u].l : nodes[u].r; ch != -1) {
                        Agg nxt = comb(acc, self().node_agg(ch));
                        if (!pred(nxt)) {
                            u = ch;
                            continue;
                        }
                        acc = std::move(nxt);
                        len += nodes[ch].cnt;
                    }
                    Agg nxt = comb(acc, self().val_agg(nodes[u].val));
                    if (!pred(nxt)) break;
                    acc = std::move(nxt);
                    ++len;
                    u = Right ? nodes[u].r : nodes[u].l;
                }
            }
            root = merge(t1, t2);
            return Right ? pos + len : pos - len;
        }

        template<bool Upper, class Key, class Comp>
        int bound_subtree(int u, const Key &k, Comp &c) const {
            int res = 0;
            for (; u != -1;) {
                push(u);
                bool gl;
                if constexpr (Upper) gl = c(k, nodes[u].val);
                else gl = !c(nodes[u].val, k);
                if (gl) u = nodes[u].l;
                else {
                    res += cnt(nodes[u].l) + 1;
                    u = nodes[u].r;
                }
            }
            return res;
        }

        template<bool Upper, class Key, class Comp>
        int bound_range(int l, int r, const Key &k, Comp &c) const {
            assert(0 <= l && l <= r && r <= size());
            if (l == r) return l;
            if (l == 0 && r == size()) return bound_subtree<Upper>(root, k, c);
            return l + with_range(l, r, [&](int t2) { return bound_subtree<Upper>(t2, k, c); });
        }

        int find_node(int p) const {
            assert(0 <= p && p < size());
            for (int u = root;;) {
                push(u);
                int lc = cnt(nodes[u].l);
                if (p < lc) u = nodes[u].l;
                else if (p == lc) return u;
                else {
                    p -= lc + 1;
                    u = nodes[u].r;
                }
            }
        }

        const S &get_ref(int p) const { return nodes[find_node(p)].val; }
        S &get_mut_ref(int p) requires (!HasProxy) { return nodes[find_node(p)].val; }

        template<class Self>
        [[nodiscard]] auto iter_at(this Self &me, int p) {
            if constexpr (std::is_const_v<Self>) return const_iterator(&me, p);
            else return iterator(&me, p);
        }

    public:
        [[nodiscard]] int size() const { return cnt(root); }
        [[nodiscard]] bool empty() const { return root == -1; }
        [[nodiscard]] auto begin(this auto &me) { return me.iter_at(0); }
        [[nodiscard]] auto end(this auto &me) { return me.iter_at(me.size()); }
        [[nodiscard]] const_iterator cbegin() const { return const_iterator(this, 0); }
        [[nodiscard]] const_iterator cend() const { return const_iterator(this, size()); }
        void reserve(std::size_t n) { nodes.reserve(n); }

        void clear() {
            nodes.clear();
            free_list.clear();
            root = -1;
        }

        [[nodiscard]] S get(int p) const { return get_ref(p); }

        template<class Self>
        [[nodiscard]] decltype(auto) operator[](this Self &&me, int p) {
            if constexpr (std::is_const_v<std::remove_reference_t<Self>>) return me.get_ref(p);
            else if constexpr (HasProxy) {
                assert(0 <= p && p < me.size());
                return reference_proxy(&me, p);
            } else return me.get_mut_ref(p);
        }

        [[nodiscard]] decltype(auto) front(this auto &&me) { return me[0]; }
        [[nodiscard]] decltype(auto) back(this auto &&me) { return me[me.size() - 1]; }

        void set(int p, S val) { update(p, [&](S &c) { c = std::move(val); }); }

        template<class Fn> requires Callable<Fn&, S&>
        void update(int p, Fn &&fn) {
            assert(0 <= p && p < size());
            if constexpr (HasProxy) update_dfs(root, p, fn);
            else fn(nodes[find_node(p)].val);
        }

        void insert(int p, S val) {
            assert(0 <= p && p <= size());
            root = insert_dfs(root, p, alloc_node(std::move(val)));
        }

        void insert_range(int p, const std::vector<S> &v) {
            assert(0 <= p && p <= size());
            if (v.empty()) return;
            int mid = build_nodes(v);
            auto [t1, t2] = split(root, p);
            root = merge(merge(t1, mid), t2);
        }

        void push_back(S v) {
            int id = alloc_node(std::move(v));
            root = merge(root, id);
        }

        void push_front(S v) {
            int id = alloc_node(std::move(v));
            root = merge(id, root);
        }

        S erase(int p) {
            assert(0 <= p && p < size());
            return with_range(p, p + 1, [&](int &t) {
                S v = std::move(nodes[t].val);
                free_node(t);
                t = -1;
                return v;
            });
        }

        void erase_range(int l, int r) {
            assert(0 <= l && l <= r && r <= size());
            if (l < r)
                with_range(l, r, [&](int &t) {
                    free_subtree(t);
                    t = -1;
                });
        }

        S pop_back() { return erase(size() - 1); }
        S pop_front() { return erase(0); }

        void reverse(int l, int r) const {
            assert(0 <= l && l <= r && r <= size());
            if (r - l <= 1) return;
            if (l == 0 && r == size()) {
                apply_rev(root);
                return;
            }
            with_range(l, r, [&](int t) { apply_rev(t); });
        }

        void reverse() const { apply_rev(root); }

        void rotate(int l, int m, int r) const {
            assert(0 <= l && l <= m && m <= r && r <= size());
            if (l == m || m == r) return;
            auto [t1, t234] = split(root, l);
            auto [t2, t34] = split(t234, m - l);
            auto [t3, t4] = split(t34, r - m);
            root = merge(merge(t1, t3), merge(t2, t4));
        }

        [[nodiscard]] Agg prod(int l, int r) const requires has_agg {
            assert(0 <= l && l <= r && r <= size());
            if (l == r) return self().agg_e();
            if (l == 0 && r == size()) return self().node_agg(root);
            return prod_dfs(root, l, r);
        }

        [[nodiscard]] Agg all_prod() const requires has_agg { return root == -1 ? self().agg_e() : self().node_agg(root); }

        // 木上二分探索: 期待 O(log N)
        template<class P> requires (has_agg && Predicate<P&, const Agg&>)
        [[nodiscard]] int max_right(int l, P &&p) const { return search_bound<true>(l, p); }

        template<auto p> requires (has_agg && Predicate<decltype(p), const Agg&>)
        [[nodiscard]] int max_right(int l) const { return max_right(l, p); }

        template<class P> requires (has_agg && Predicate<P&, const Agg&>)
        [[nodiscard]] int min_left(int r, P &&p) const { return search_bound<false>(r, p); }

        template<auto p> requires (has_agg && Predicate<decltype(p), const Agg&>)
        [[nodiscard]] int min_left(int r) const { return min_left(r, p); }

        // ソート済み列 / 区間 [l, r) での二分探索: 期待 O(log N)
        template<class K = S, class C = std::less<>> requires Comparator<C&, S, K>
        [[nodiscard]] auto lower_bound(this auto &me, const K &k, C &&c = {}) { return me.iter_at(me.template bound_subtree<false>(me.root, k, c)); }

        template<class K = S, class C = std::less<>> requires Comparator<C&, S, K>
        [[nodiscard]] auto lower_bound(this auto &me, int l, int r, const K &k, C &&c = {}) { return me.iter_at(me.template bound_range<false>(l, r, k, c)); }

        template<class K = S, class C = std::less<>> requires Comparator<C&, K, S>
        [[nodiscard]] auto upper_bound(this auto &me, const K &k, C &&c = {}) { return me.iter_at(me.template bound_subtree<true>(me.root, k, c)); }

        template<class K = S, class C = std::less<>> requires Comparator<C&, K, S>
        [[nodiscard]] auto upper_bound(this auto &me, int l, int r, const K &k, C &&c = {}) { return me.iter_at(me.template bound_range<true>(l, r, k, c)); }

        [[nodiscard]] std::vector<S> to_vector() const {
            std::vector<S> res;
            res.reserve(std::size_t(size()));
            std::vector<int> st;
            for (int u = root; u != -1 || !st.empty();) {
                while (u != -1) {
                    push(u);
                    st.push_back(u);
                    u = nodes[u].l;
                }
                u = st.back();
                st.pop_back();
                res.push_back(nodes[u].val);
                u = nodes[u].r;
            }
            return res;
        }
    };

    template<class S, bool HasMonoid, class F, bool HasLazy>
    struct implicit_treap_node {
        using acc_t = std::conditional_t<HasMonoid, S, std::monostate>;
        using lazy_t = std::conditional_t<HasLazy, std::optional<F>, std::monostate>;

        static acc_t make_acc(const S &v) {
            if constexpr (HasMonoid) return v;
            else return {};
        }

        S val;
        [[no_unique_address]] acc_t acc, rev_acc;
        [[no_unique_address]] lazy_t lazy{};
        std::uint64_t priority;
        int l = -1, r = -1, cnt = 1;
        bool rev = false;

        implicit_treap_node(S v, std::uint64_t prio)
            : val(std::move(v)), acc(make_acc(val)), rev_acc(make_acc(val)), priority(prio) {
        }
    };
} // namespace detail

/**
 * 反転・モノイド集約・遅延伝搬対応 Implicit Treap (配列ライクな乱択平衡二分探索木)
 *
 * 1. implicit_treap<S>: 動的配列 (insert / erase / reverse / rotate / get / set / lower_bound / upper_bound)
 * 2. implicit_treap<S, op, e>: モノイド区間積 + 木上二分探索 (prod / all_prod / max_right / min_left)
 * 3. implicit_treap<S, op, e, F, mapping, composition, id>: ACL lazy_segtree 互換の遅延伝搬区間作用 (apply / all_apply)
 *
 * op(a, b) は非可換でも利用可能。遅延伝搬と反転を併用する場合、mapping(f, x) は反転と可換な作用を前提とします。
 * 構築 / to_vector: O(N)、all_prod / all_apply / 全区間 reverse: O(1)、その他の基本操作: 期待 O(log N)
 */
template<class S, auto op = nullptr, auto e = nullptr, class F = std::nullptr_t,
    auto mapping = nullptr, auto composition = nullptr, auto id = nullptr>
struct implicit_treap : detail::treap_base<
            implicit_treap<S, op, e, F, mapping, composition, id>, S,
            detail::implicit_treap_node<S, !std::same_as<decltype(op), std::nullptr_t>, F, !std::same_as<F, std::nullptr_t>>,
            !std::same_as<decltype(op), std::nullptr_t>,
            std::conditional_t<!std::same_as<decltype(op), std::nullptr_t>, S, std::monostate>
        > {
    static constexpr bool has_monoid = !std::same_as<decltype(op), std::nullptr_t>;
    static constexpr bool has_lazy = !std::same_as<F, std::nullptr_t>;

    static_assert(has_monoid == !std::same_as<decltype(e), std::nullptr_t>, "implicit_treap: both op and e must be provided together");
    static_assert(has_lazy == !std::same_as<decltype(mapping), std::nullptr_t> &&
                  has_lazy == !std::same_as<decltype(composition), std::nullptr_t> &&
                  has_lazy == !std::same_as<decltype(id), std::nullptr_t>,
                  "implicit_treap: F, mapping, composition, and id must be provided together");
    static_assert(!has_lazy || has_monoid, "implicit_treap: lazy mode requires op and e");
    static_assert(!has_monoid || (Function<decltype(op), S, const S&, const S&> && Function<decltype(e), S>),
                  "implicit_treap: op must be callable as S(S, S) and e as S()");
    static_assert(!has_lazy || (Function<decltype(mapping), S, const F&, const S&> &&
                                Function<decltype(composition), F, const F&, const F&> && Function<decltype(id), F>),
                  "implicit_treap: mapping(F, S) -> S, composition(F, F) -> F, and id() -> F are required");

private:
    using node = detail::implicit_treap_node<S, has_monoid, F, has_lazy>;
    using base = detail::treap_base<implicit_treap, S, node, has_monoid, std::conditional_t<has_monoid, S, std::monostate>>;
    friend base;
    using base::nodes;
    using base::root;
    using base::cnt;

    static S agg_e() requires has_monoid { return e(); }
    static S agg_op(const S &a, const S &b) requires has_monoid { return op(a, b); }
    const S &node_agg(int u) const requires has_monoid { return nodes[u].acc; }
    static const S &val_agg(const S &v) requires has_monoid { return v; }

    void apply_rev_node(int u) const {
        if (u == -1) return;
        node &nd = nodes[u];
        if (nd.l == -1 && nd.r == -1) return;
        nd.rev = !nd.rev;
        if constexpr (has_monoid) std::swap(nd.acc, nd.rev_acc);
    }

    void apply_lazy(int u, const F &f) const requires has_lazy {
        if (u == -1) return;
        node &nd = nodes[u];
        nd.val = mapping(f, nd.val);
        if (nd.l == -1 && nd.r == -1) {
            nd.acc = nd.rev_acc = nd.val;
            return;
        }
        nd.acc = mapping(f, nd.acc);
        nd.rev_acc = mapping(f, nd.rev_acc);
        nd.lazy = nd.lazy ? composition(f, *nd.lazy) : f;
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
        if constexpr (has_lazy)
            if (nd.lazy) {
                apply_lazy(nd.l, *nd.lazy);
                apply_lazy(nd.r, *nd.lazy);
                nd.lazy.reset();
            }
    }

    void pull_node(int u) const {
        if (u == -1) return;
        node &nd = nodes[u];
        nd.cnt = 1 + cnt(nd.l) + cnt(nd.r);
        if constexpr (has_monoid) {
            S fwd = nd.val, bwd = nd.val;
            if (nd.l != -1) {
                fwd = op(nodes[nd.l].acc, fwd);
                bwd = op(bwd, nodes[nd.l].rev_acc);
            }
            if (nd.r != -1) {
                fwd = op(fwd, nodes[nd.r].acc);
                bwd = op(nodes[nd.r].rev_acc, bwd);
            }
            nd.acc = std::move(fwd);
            nd.rev_acc = std::move(bwd);
        }
    }

public:
    implicit_treap() = default;

    explicit implicit_treap(int n) requires (has_monoid || std::default_initializable<S>) {
        assert(n >= 0);
        if (!n) return;
        if constexpr (has_monoid) root = this->build_nodes(std::vector<S>(std::size_t(n), e()));
        else root = this->build_nodes(std::vector<S>(std::size_t(n)));
    }

    explicit implicit_treap(int n, const S &val) {
        assert(n >= 0);
        if (n) root = this->build_nodes(std::vector<S>(std::size_t(n), val));
    }

    explicit implicit_treap(const std::vector<S> &v) { if (!v.empty()) root = this->build_nodes(v); }

    void apply(int p, const F &f) requires has_lazy { this->update(p, [&](S &c) { c = mapping(f, c); }); }

    void apply(int l, int r, const F &f) requires has_lazy {
        assert(0 <= l && l <= r && r <= this->size());
        if (l == r) return;
        if (l == 0 && r == this->size()) {
            apply_lazy(root, f);
            return;
        }
        this->range_dfs(root, l, r, [](int) { return false; }, [&](int u) {
                            apply_lazy(u, f);
                            return true;
                        }, [&](S &v) { v = mapping(f, v); });
    }

    void all_apply(const F &f) requires has_lazy { if (root != -1) apply_lazy(root, f); }
};
