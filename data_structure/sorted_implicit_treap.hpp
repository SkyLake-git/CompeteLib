#pragma once

#include "./implicit_treap.hpp"

/**
 * 常にソート順を維持する Implicit Treap (順序統計量・モノイド集約対応 multiset)
 *
 * - k 番目アクセス、insert / insert_unique / erase_one / erase_all / erase_at / replace_at、
 *   lower_bound / upper_bound / contains / count をすべて期待 O(log N) で実行
 * - op, e を指定すると、ソート済み列上の区間集約 (prod / all_prod) や二分探索 (max_right / min_left) も利用可能
 */
template<
    class S,
    class Compare = std::less<>,
    auto op = nullptr,
    auto e = nullptr
>
struct sorted_implicit_treap {
    static constexpr bool has_monoid = implicit_treap<S, op, e>::has_monoid;
    static_assert(Comparator<const Compare &, S>,
                  "sorted_implicit_treap: Compare must be callable as bool(const S &, const S &)");

private:
    implicit_treap<S, op, e> tree;
    [[no_unique_address]] Compare comp{};

public:
    using const_iterator = typename implicit_treap<S, op, e>::const_iterator;
    using iterator = const_iterator;
    using reference = typename implicit_treap<S, op, e>::reference;

    sorted_implicit_treap() = default;
    explicit sorted_implicit_treap(Compare c) : comp(std::move(c)) {}
    explicit sorted_implicit_treap(int n, const S &val, Compare c = {}) : tree(n, val), comp(std::move(c)) {}
    explicit sorted_implicit_treap(std::vector<S> v, Compare c = {}) : comp(std::move(c)) {
        std::ranges::stable_sort(v, comp);
        tree = implicit_treap<S, op, e>(v);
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
        const int pos = static_cast<int>(upper_bound(val) - begin());
        tree.insert(pos, std::move(val));
        return pos;
    }

    // 等価な要素が存在しない場合のみ挿入し、挿入されたかを返す: 期待 O(log N)
    bool insert_unique(S val) {
        const auto it = lower_bound(val);
        if (it != end() && !comp(val, *it)) return false;
        tree.insert(static_cast<int>(it - begin()), std::move(val));
        return true;
    }

    // 複数要素をソート順を保って追加
    void insert_range(const std::vector<S> &v) {
        if (v.empty()) return;
        if (tree.empty()) {
            std::vector<S> sv = v;
            std::ranges::stable_sort(sv, comp);
            tree = implicit_treap<S, op, e>(sv);
            return;
        }
        tree.reserve(static_cast<std::size_t>(tree.size()) + v.size());
        for (const S &x : v) insert(x);
    }

    // key と等価な要素を 1 つ削除: 期待 O(log N)
    template<class Key = S> requires BiComparator<const Compare &, S, Key>
    bool erase_one(const Key &key) {
        const auto it = lower_bound(key);
        if (it == end() || comp(key, *it)) return false;
        tree.erase(static_cast<int>(it - begin()));
        return true;
    }

    // key と等価な要素をすべて削除し個数を返す: 期待 O(削除数 + log N)
    template<class Key = S> requires BiComparator<const Compare &, S, Key>
    int erase_all(const Key &key) {
        const int l = static_cast<int>(lower_bound(key) - begin());
        const int r = static_cast<int>(upper_bound(key) - begin());
        tree.erase_range(l, r);
        return r - l;
    }

    S erase_at(int p) { return tree.erase(p); }
    int replace_at(int p, S val) { tree.erase(p); return insert(std::move(val)); }
    void erase_range(int l, int r) { tree.erase_range(l, r); }
    S pop_front() { return tree.pop_front(); }
    S pop_back() { return tree.pop_back(); }

    // 二分探索: 期待 O(log N)
    template<class Key = S> requires Comparator<const Compare &, S, Key>
    [[nodiscard]] const_iterator lower_bound(const Key &key) const { return tree.lower_bound(key, comp); }
    template<class Key = S> requires Comparator<const Compare &, S, Key>
    [[nodiscard]] const_iterator lower_bound(int l, int r, const Key &key) const { return tree.lower_bound(l, r, key, comp); }
    template<class Key = S> requires Comparator<const Compare &, Key, S>
    [[nodiscard]] const_iterator upper_bound(const Key &key) const { return tree.upper_bound(key, comp); }
    template<class Key = S> requires Comparator<const Compare &, Key, S>
    [[nodiscard]] const_iterator upper_bound(int l, int r, const Key &key) const { return tree.upper_bound(l, r, key, comp); }

    template<class Key = S> requires BiComparator<const Compare &, S, Key>
    [[nodiscard]] bool contains(const Key &key) const {
        const auto it = lower_bound(key);
        return it != end() && !comp(key, *it);
    }

    template<class Key = S> requires BiComparator<const Compare &, S, Key>
    [[nodiscard]] int count(const Key &key) const {
        return static_cast<int>(upper_bound(key) - lower_bound(key));
    }

    [[nodiscard]] S prod(int l, int r) const requires has_monoid { return tree.prod(l, r); }
    [[nodiscard]] S all_prod() const requires has_monoid { return tree.all_prod(); }

    template<class Pred> requires (has_monoid && Predicate<Pred &, const S &>)
    [[nodiscard]] int max_right(int l, Pred &&pred) const { return tree.max_right(l, std::forward<Pred>(pred)); }
    template<auto pred> requires (has_monoid && Predicate<decltype(pred), const S &>)
    [[nodiscard]] int max_right(int l) const { return tree.template max_right<pred>(l); }

    template<class Pred> requires (has_monoid && Predicate<Pred &, const S &>)
    [[nodiscard]] int min_left(int r, Pred &&pred) const { return tree.min_left(r, std::forward<Pred>(pred)); }
    template<auto pred> requires (has_monoid && Predicate<decltype(pred), const S &>)
    [[nodiscard]] int min_left(int r) const { return tree.template min_left<pred>(r); }

    [[nodiscard]] std::vector<S> to_vector() const { return tree.to_vector(); }
};
