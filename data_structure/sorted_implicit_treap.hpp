#pragma once

#include "./implicit_treap.hpp"

/**
 * 常にソート順を維持する Implicit Treap (順序統計量・モノイド集約対応 multiset)
 *
 * すべての挿入・削除操作で Compare によるソート順を常に保ちます。
 * - k 番目アクセス (get / operator[])、insert / insert_unique / erase_one / erase_all / erase_at、
 *   lower_bound / upper_bound / contains / count をすべて期待 O(log N) で実行
 * - op, e を指定すると、ソート済み列上の区間集約 (prod / all_prod) や二分探索 (max_right / min_left) も利用可能
 */
template<
    class S,
    class Compare = std::less<>,
    auto op = detail::implicit_treap_default_tag{},
    auto e = detail::implicit_treap_default_tag{}
>
struct sorted_implicit_treap {
    static constexpr bool has_monoid = implicit_treap<S, op, e>::has_monoid;

    static_assert(
        Predicate<const Compare&, const S&, const S&>,
        "sorted_implicit_treap: Compare must be invocable as bool(const S &, const S &)"
    );

private:
    implicit_treap<S, op, e> tree;
    [[no_unique_address]] Compare comp{};

public:
    using const_iterator = typename implicit_treap<S, op, e>::const_iterator;
    using iterator = const_iterator;

    sorted_implicit_treap() = default;

    explicit sorted_implicit_treap(Compare c) : comp(std::move(c)) {
    }

    explicit sorted_implicit_treap(int n, const S &val, Compare c = {})
        : tree(n, val), comp(std::move(c)) {
    }

    explicit sorted_implicit_treap(std::vector<S> v, Compare c = {})
        : comp(std::move(c)) {
        std::stable_sort(v.begin(), v.end(), comp);
        tree = implicit_treap<S, op, e>(v);
    }

    [[nodiscard]] int size() const {
        return tree.size();
    }

    [[nodiscard]] bool empty() const {
        return tree.empty();
    }

    [[nodiscard]] const_iterator begin() const {
        return tree.begin();
    }

    [[nodiscard]] const_iterator end() const {
        return tree.end();
    }

    [[nodiscard]] const_iterator cbegin() const {
        return tree.cbegin();
    }

    [[nodiscard]] const_iterator cend() const {
        return tree.cend();
    }

    void reserve(std::size_t n) {
        tree.reserve(n);
    }

    void clear() {
        tree.clear();
    }

    // ソート順で p 番目の要素 (0-indexed) を取得: 期待 O(log N)
    [[nodiscard]] S get(int p) const {
        return tree.get(p);
    }

    [[nodiscard]] S operator[](int p) const {
        return tree.get(p);
    }

    [[nodiscard]] S front() const {
        return tree.front();
    }

    [[nodiscard]] S back() const {
        return tree.back();
    }

    // ソート順を保つ位置に安定挿入し、挿入位置を返す: 期待 O(log N)
    int insert(S val) {
        const auto &ctree = tree;
        const int pos = static_cast<int>(ctree.upper_bound(val, comp) - ctree.begin());
        tree.insert(pos, std::move(val));
        return pos;
    }

    // 等価な要素が存在しない場合のみ挿入し、挿入されたかを返す: 期待 O(log N)
    bool insert_unique(S val) {
        const auto &ctree = tree;
        const auto it = ctree.lower_bound(val, comp);
        if (it != ctree.end() && !std::invoke(comp, val, *it)) {
            return false;
        }
        tree.insert(static_cast<int>(it - ctree.begin()), std::move(val));
        return true;
    }

    // 複数要素をソート順を保って追加: 空なら O(|v| log |v|)、非空なら期待 O(|v| log(N + |v|))
    void insert_range(const std::vector<S> &v) {
        if (v.empty()) return;
        if (tree.empty()) {
            std::vector<S> sorted_v = v;
            std::stable_sort(sorted_v.begin(), sorted_v.end(), comp);
            tree = implicit_treap<S, op, e>(sorted_v);
            return;
        }
        tree.reserve(static_cast<std::size_t>(tree.size()) + v.size());
        for (const S &x: v) {
            insert(x);
        }
    }

    // key と等価な要素を 1 つ削除 (削除できたか返す): 期待 O(log N)
    template<class Key = S>
        requires (Predicate<const Compare&, const S&, const Key&> &&
                  Predicate<const Compare&, const Key&, const S&>)
    bool erase_one(const Key &key) {
        const auto &ctree = tree;
        const auto it = ctree.lower_bound(key, comp);
        if (it == ctree.end() || std::invoke(comp, key, *it)) {
            return false;
        }
        tree.erase(static_cast<int>(it - ctree.begin()));
        return true;
    }

    // key と等価な要素をすべて削除し、削除個数を返す: 期待 O(削除数 + log N)
    template<class Key = S>
        requires (Predicate<const Compare&, const S&, const Key&> &&
                  Predicate<const Compare&, const Key&, const S&>)
    int erase_all(const Key &key) {
        const auto &ctree = tree;
        const int l = static_cast<int>(ctree.lower_bound(key, comp) - ctree.begin());
        const int r = static_cast<int>(ctree.upper_bound(key, comp) - ctree.begin());
        tree.erase_range(l, r);
        return r - l;
    }

    // ソート順で p 番目の要素を削除して返す: 期待 O(log N)
    S erase_at(int p) {
        return tree.erase(p);
    }

    // ソート順の区間 [l, r) を一括削除: 期待 O((r - l) + log N)
    void erase_range(int l, int r) {
        tree.erase_range(l, r);
    }

    S pop_front() {
        return tree.pop_front();
    }

    S pop_back() {
        return tree.pop_back();
    }

    // !comp(a[i], key) となる最小の要素を指すイテレータ (存在しなければ end()): 期待 O(log N)
    template<class Key = S>
        requires Predicate<const Compare&, const S&, const Key&>
    [[nodiscard]] const_iterator lower_bound(const Key &key) const {
        return tree.lower_bound(key, comp);
    }

    // 区間 [l, r) 内で !comp(a[i], key) となる最小の要素を指すイテレータ (存在しなければ begin() + r): 期待 O(log N)
    template<class Key = S>
        requires Predicate<const Compare&, const S&, const Key&>
    [[nodiscard]] const_iterator lower_bound(int l, int r, const Key &key) const {
        return tree.lower_bound(l, r, key, comp);
    }

    // comp(key, a[i]) となる最小の要素を指すイテレータ (存在しなければ end()): 期待 O(log N)
    template<class Key = S>
        requires Predicate<const Compare&, const Key&, const S&>
    [[nodiscard]] const_iterator upper_bound(const Key &key) const {
        return tree.upper_bound(key, comp);
    }

    // 区間 [l, r) 内で comp(key, a[i]) となる最小の要素を指すイテレータ (存在しなければ begin() + r): 期待 O(log N)
    template<class Key = S>
        requires Predicate<const Compare&, const Key&, const S&>
    [[nodiscard]] const_iterator upper_bound(int l, int r, const Key &key) const {
        return tree.upper_bound(l, r, key, comp);
    }

    // key と等価な要素が含まれるか判定: 期待 O(log N)
    template<class Key = S>
        requires (Predicate<const Compare&, const S&, const Key&> &&
                  Predicate<const Compare&, const Key&, const S&>)
    [[nodiscard]] bool contains(const Key &key) const {
        const auto it = tree.lower_bound(key, comp);
        return it != tree.end() && !std::invoke(comp, key, *it);
    }

    // key と等価な要素の個数を返す: 期待 O(log N)
    template<class Key = S>
        requires (Predicate<const Compare&, const S&, const Key&> &&
                  Predicate<const Compare&, const Key&, const S&>)
    [[nodiscard]] int count(const Key &key) const {
        return static_cast<int>(tree.upper_bound(key, comp) - tree.lower_bound(key, comp));
    }

    // ソート順の区間 [l, r) のモノイド積を取得: 期待 O(log N)
    [[nodiscard]] S prod(int l, int r) const requires has_monoid {
        return tree.prod(l, r);
    }

    // 全要素のモノイド積を取得: O(1)
    [[nodiscard]] S all_prod() const requires has_monoid {
        return tree.all_prod();
    }

    template<class Pred>
        requires (has_monoid && Predicate<Pred&, S>)
    [[nodiscard]] int max_right(int l, Pred &&pred) const {
        return tree.max_right(l, std::forward<Pred>(pred));
    }

    template<auto pred>
        requires (has_monoid && Predicate<decltype(pred), S>)
    [[nodiscard]] int max_right(int l) const {
        return tree.template max_right<pred>(l);
    }

    template<class Pred>
        requires (has_monoid && Predicate<Pred&, S>)
    [[nodiscard]] int min_left(int r, Pred &&pred) const {
        return tree.min_left(r, std::forward<Pred>(pred));
    }

    template<auto pred>
        requires (has_monoid && Predicate<decltype(pred), S>)
    [[nodiscard]] int min_left(int r) const {
        return tree.template min_left<pred>(r);
    }

    [[nodiscard]] std::vector<S> to_vector() const {
        return tree.to_vector();
    }
};
