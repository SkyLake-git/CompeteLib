#pragma once

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <functional>
#include <numeric>
#include <optional>
#include <ranges>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "./typings.hpp"

/**
 * 汎用尺取り法 O(n)
 * @param n
 * @param is_ok is_ok(l, r): r を追加しても条件を満たすかどうか
 * @param apply apply(l, r): 区間 l, r を答えに反映させる
 */
template<Arithmetic T, Callable<T, T> Validator, Callable<T, T> Applier>
void sliding_window(T n, Validator &&is_ok, Applier &&apply) {
    T right = 0;

    for (T left = 0; left < n; ++left) {
        if (right < left) {
            right = left;
        }

        while (right < n && is_ok(left, right)) {
            ++right;
        }

        apply(left, right);
    }
}

/**
 * 汎用尺取り法 + 区間和管理 O(n)
 * (r - l + 1) で範囲内の要素数
 *
 * @param n
 * @param is_ok is_ok(l, r): r を追加しても条件を満たすかどうか
 * @param apply apply(l, r): 区間 l, r を答えに反映させる
 * @param add_right add_right(r): r を区間和に追加する
 * @param sub_left sub_left(l): l を区間和から引く
 */
template<Arithmetic T, Callable<T, T> Validator, Callable<T, T> Applier, Callable<T> Addition, Callable<T> Subtraction>
void sliding_window(T n, Validator &&is_ok, Applier &&apply, Addition &&add_right, Subtraction &&sub_left) {
    T right = 0;
    for (T left = 0; left < n; ++left) {
        while (right < n && is_ok(left, right)) {
            add_right(right);
            ++right;
        }

        apply(left, right);

        if (right == left) {
            ++right;
        } else {
            sub_left(left);
        }
    }
}

/**
 * 二分探索 O(log n)
 *
 * @param ok 条件を満たすと分かっている値
 * @param ng 条件を満たさないと分かっている値
 * @param is_ok is_ok(mid): mid が条件を満たすかどうか
 * @return {ok: 条件を満たす値の中で最大の値, ng: 条件を満たさない値の中で最小の値}
 */
template<Arithmetic T, Callable<T> Validator>
std::pair<T, T> bisect(T ok, T ng, Validator &&is_ok) {
    while (std::abs(ok - ng) > 1) {
        T mid = std::midpoint(ok, ng); // オーバーフローが起こりにくいらしい

        if (is_ok(mid)) {
            ok = mid;
        } else {
            ng = mid;
        }
    }

    return {ok, ng};
}

/**
 * 元の変数を変更する二分探索 O(log n)
 *
 * @param ok 条件を満たすと分かっている値
 * @param ng 条件を満たさないと分かっている値
 * @param is_ok is_ok(mid): mid が条件を満たすかどうか
 */
template<Arithmetic T, Callable<T> Validator>
void bisect(T &ok, T &ng, Validator &&is_ok) {
    while (std::abs(ok - ng) > 1) {
        T mid = std::midpoint(ok, ng); // オーバーフローが起こりにくいらしい

        if (is_ok(mid)) {
            ok = mid;
        } else {
            ng = mid;
        }
    }
}

/**
 * オイラーツアー: O(n)
 *
 * @param root 探索を開始する頂点
 * @param explore explore(u) -> v[T]: その頂点に繋がっている頂点を全て返す
 * @param apply_pre apply_pre(u): 行きがけを記録する
 * @param apply_post apply_post(u): 帰りがけを記録する
 */
template<Arithmetic T, Callable<T> Explorer, Callable<T> PreApplier, Callable<T> PostApplier>
    requires Iterable<std::remove_cvref_t<std::invoke_result_t<Explorer, T>>, T>
void euler_tour(T root, Explorer &&explore, PreApplier &&apply_pre, PostApplier &&apply_post) {
    auto dfs = [&](this auto &&self, T s, T p) -> void {
        apply_pre(s);
        for (T next: explore(s)) {
            if (next == p) {
                continue;
            }

            self(next, s);
        }
        apply_post(s);
    };

    dfs(root, root);
}

/**
 * 頂点ごとの入出時刻を記録するオイラーツアー: O(n)
 *
 * @param n 頂点の数
 * @param root 探索を開始する頂点
 * @param explore explore(u) -> v[T]: その頂点に繋がっている頂点を全て返す
 * @param apply_pre apply_pre(u): 行きがけを記録する
 * @param apply_post apply_post(u): 帰りがけを記録する
 * @param in 頂点 u について、入った時刻
 * @param out 頂点 u について、抜けた時刻
 */
template<Arithmetic T, Callable<T> Explorer, Callable<T> PreApplier, Callable<T> PostApplier>
    requires Iterable<std::remove_cvref_t<std::invoke_result_t<Explorer, T>>, T>
void euler_tour(T n, T root, Explorer &&explore, PreApplier &&apply_pre, PostApplier &&apply_post, std::vector<T> &in, std::vector<T> &out) {
    int time = 0;

    // fixme: resize?
    assert(std::cmp_greater_equal(in.size(), n));
    assert(std::cmp_greater_equal(out.size(), n));
    auto dfs = [&](this auto &&self, T s, T p) -> void {
        in[s] = time++;
        apply_pre(s);
        for (T next: explore(s)) {
            if (next == p) {
                continue;
            }

            self(next, s);
        }

        out[s] = time;
        apply_post(s);
    };

    dfs(root, root);
}

/**
 * ランレングス圧縮 O(n)
 * 隣接する同じ要素を (値, 連続する個数) のペアにまとめる
 *
 * @tparam Count 個数の型 (デフォルト: long long)
 * @param range 圧縮対象の列 (string, vector, array, ranges ビューなど)
 * @param eq 同値判定関数 (デフォルト: std::equal_to<>)
 * @return (要素, 連続個数) の vector
 */
template<Arithmetic Count = long long, std::ranges::input_range R, class Pred = std::equal_to<>>
    requires (!std::is_bounded_array_v<std::remove_cvref_t<R>> ||
              !std::is_same_v<std::remove_cv_t<std::remove_extent_t<std::remove_cvref_t<R>>>, char>) &&
             std::predicate<Pred &, const std::ranges::range_value_t<R> &, const std::ranges::range_value_t<R> &>
std::vector<std::pair<std::ranges::range_value_t<R>, Count>> run_length_encode(R &&range, Pred &&eq = {}) {
    using T = std::ranges::range_value_t<R>;
    std::vector<std::pair<T, Count>> res;
    for (auto &&x: range) {
        if (!res.empty() && std::invoke(eq, res.back().first, x)) {
            ++res.back().second;
        } else {
            res.emplace_back(x, Count{1});
        }
    }
    return res;
}

/**
 * 文字列リテラル / C 文字列向けランレングス圧縮 O(n)
 *
 * @tparam Count 個数の型 (デフォルト: long long)
 * @param s NULL 終端文字列
 * @param eq 同値判定関数 (デフォルト: std::equal_to<>)
 * @return (文字, 連続個数) の vector
 */
template<Arithmetic Count = long long, class Pred = std::equal_to<>>
    requires std::predicate<Pred &, const char &, const char &>
std::vector<std::pair<char, Count>> run_length_encode(const char *s, Pred &&eq = {}) {
    return run_length_encode<Count>(std::string_view{s}, std::forward<Pred>(eq));
}
