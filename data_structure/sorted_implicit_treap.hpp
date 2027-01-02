#pragma once
#include "./implicit_treap.hpp"

/**
 * 常にソート順を維持する Implicit Treap (順序統計量・モノイド集約対応 multiset)
 *
 * - k 番目アクセス、insert / insert_unique / erase_one / erase_all / erase_at / replace_at、
 *   lower_bound / upper_bound / contains / count をすべて期待 O(log N) で実行
 * - op, e を指定すると、ソート済み列上の区間集約 (prod / all_prod) や二分探索 (max_right / min_left) も利用可能
 */
template<class S, class Compare = std::less<>, auto op = nullptr, auto e = nullptr>
struct sorted_implicit_treap {
    static constexpr bool has_monoid = implicit_treap<S, op, e>::has_monoid;
    static_assert(Comparator<const Compare&, S>, "sorted_implicit_treap: Compare must be callable as bool(const S &, const S &)");

private:
    using tree_t = implicit_treap<S, op, e>;
    tree_t tree;
    [[no_unique_address]] Compare comp{};

public:
    using const_iterator = typename tree_t::const_iterator;
    using iterator = const_iterator;
    using reference = typename tree_t::reference;

    sorted_implicit_treap() = default;

    explicit sorted_implicit_treap(Compare c) : comp(std::move(c)) {
    }

    explicit sorted_implicit_treap(int n, const S &val, Compare c = {}) : tree(n, val), comp(std::move(c)) {
    }

    explicit sorted_implicit_treap(std::vector<S> v, Compare c = {}) : comp(std::move(c)) {
        std::ranges::stable_sort(v, comp);
        tree = tree_t(v);
    }

    [[nodiscard]] int size() const { return tree.size(); }
    [[nodiscard]] bool empty() const { return tree.empty(); }
    [[nodiscard]] const_iterator begin() const { return tree.begin(); }
    [[nodiscard]] const_iterator end() const { return tree.end(); }
    [[nodiscard]] const_iterator cbegin() const { return tree.cbegin(); }
    [[nodiscard]] const_iterator cend() const { return tree.cend(); }
    void reserve(std::size_t n) { tree.reserve(n); }
    void clear() { tree.clear(); }

    [[nodiscard]] S get(int p) const { return tree.get(p); }
    [[nodiscard]] reference get_mut_unchecked(int p) { return tree[p]; }
    [[nodiscard]] S operator[](int p) const { return tree.get(p); }
    [[nodiscard]] S front() const { return tree.front(); }
    [[nodiscard]] S back() const { return tree.back(); }

    // ソート順を保つ位置に安定挿入し、挿入位置を返す: 期待 O(log N)
    int insert(S val) {
        int p = int(upper_bound(val) - begin());
        tree.insert(p, std::move(val));
        return p;
    }

    // 等価な要素が存在しない場合のみ挿入し、挿入されたかを返す: 期待 O(log N)
    bool insert_unique(S val) {
        auto it = lower_bound(val);
        if (it != end() && !comp(val, *it)) return false;
        tree.insert(int(it - begin()), std::move(val));
        return true;
    }

    // 複数要素をソート順を保って追加
    void insert_range(const std::vector<S> &v) {
        if (v.empty()) return;
        if (tree.empty()) {
            auto sv = v;
            std::ranges::stable_sort(sv, comp);
            tree = tree_t(sv);
            return;
        }
        tree.reserve(std::size_t(tree.size()) + v.size());
        for (const S &x: v) insert(x);
    }

    // key と等価な要素を 1 つ削除: 期待 O(log N)
    template<class K = S> requires BiComparator<const Compare&, S, K>
    bool erase_one(const K &k) {
        auto it = lower_bound(k);
        if (it == end() || comp(k, *it)) return false;
        tree.erase(int(it - begin()));
        return true;
    }

    // key と等価な要素をすべて削除し個数を返す: 期待 O(削除数 + log N)
    template<class K = S> requires BiComparator<const Compare&, S, K>
    int erase_all(const K &k) {
        int l = int(lower_bound(k) - begin()), r = int(upper_bound(k) - begin());
        tree.erase_range(l, r);
        return r - l;
    }

    S erase_at(int p) { return tree.erase(p); }

    int replace_at(int p, S val) {
        tree.erase(p);
        return insert(std::move(val));
    }

    void erase_range(int l, int r) { tree.erase_range(l, r); }
    S pop_front() { return tree.pop_front(); }
    S pop_back() { return tree.pop_back(); }

    // 二分探索: 期待 O(log N)
    template<class K = S> requires Comparator<const Compare&, S, K>
    [[nodiscard]] const_iterator lower_bound(const K &k) const { return tree.lower_bound(k, comp); }

    template<class K = S> requires Comparator<const Compare&, S, K>
    [[nodiscard]] const_iterator lower_bound(int l, int r, const K &k) const { return tree.lower_bound(l, r, k, comp); }

    template<class K = S> requires Comparator<const Compare&, K, S>
    [[nodiscard]] const_iterator upper_bound(const K &k) const { return tree.upper_bound(k, comp); }

    template<class K = S> requires Comparator<const Compare&, K, S>
    [[nodiscard]] const_iterator upper_bound(int l, int r, const K &k) const { return tree.upper_bound(l, r, k, comp); }

    template<class K = S> requires BiComparator<const Compare&, S, K>
    [[nodiscard]] bool contains(const K &k) const {
        auto it = lower_bound(k);
        return it != end() && !comp(k, *it);
    }

    template<class K = S> requires BiComparator<const Compare&, S, K>
    [[nodiscard]] int count(const K &k) const { return int(upper_bound(k) - lower_bound(k)); }

    [[nodiscard]] S prod(int l, int r) const requires has_monoid { return tree.prod(l, r); }
    [[nodiscard]] S all_prod() const requires has_monoid { return tree.all_prod(); }

    template<class P> requires (has_monoid && Predicate<P&, const S&>)
    [[nodiscard]] int max_right(int l, P &&p) const { return tree.max_right(l, std::forward<P>(p)); }

    template<auto p> requires (has_monoid && Predicate<decltype(p), const S&>)
    [[nodiscard]] int max_right(int l) const { return tree.template max_right<p>(l); }

    template<class P> requires (has_monoid && Predicate<P&, const S&>)
    [[nodiscard]] int min_left(int r, P &&p) const { return tree.min_left(r, std::forward<P>(p)); }

    template<auto p> requires (has_monoid && Predicate<decltype(p), const S&>)
    [[nodiscard]] int min_left(int r) const { return tree.template min_left<p>(r); }

    [[nodiscard]] std::vector<S> to_vector() const { return tree.to_vector(); }
};
