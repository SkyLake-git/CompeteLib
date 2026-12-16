#pragma once

#include <algorithm>
#include <cassert>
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
template<Arithmetic Count = long long, NonCStringRange R, class Pred = std::equal_to<>>
    requires Predicate<Pred &, const std::ranges::range_value_t<R> &, const std::ranges::range_value_t<R> &>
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
    requires Predicate<Pred &, const char &, const char &>
std::vector<std::pair<char, Count>> run_length_encode(const char *s, Pred &&eq = {}) {
    return run_length_encode<Count>(std::string_view{s}, std::forward<Pred>(eq));
}

/**
 * 約数列挙 O(sqrt(n))
 * n の正の約数を昇順に列挙する
 *
 * @param n 対象の整数 (n <= 0 の場合は空の vector を返す)
 * @return n の正の約数を昇順に格納した vector
 */
template<Integral T>
std::vector<T> enumerate_divisors(T n) {
    std::vector<T> low, high;
    if constexpr (std::is_signed_v<T>) {
        if (n <= 0) {
            return low;
        }
    } else {
        if (n == 0) {
            return low;
        }
    }

    for (T i = 1; i <= n / i; ++i) {
        if (n % i == 0) {
            low.push_back(i);
            const T q = n / i;
            if (q != i) {
                high.push_back(q);
            }
        }
    }

    low.reserve(low.size() + high.size());
    low.insert(low.end(), high.rbegin(), high.rend());
    return low;
}

/**
 * エラトステネスの篩 O(n log log n)
 * 0 以上 n 以下の各整数が素数かどうかを判定したテーブルを返す
 *
 * @param n 上限 (n < 0 の場合は空の vector を返す)
 * @return is_prime[i] = (i が素数なら true) となる長さ n + 1 の vector<bool>
 */
template<Integral T>
std::vector<bool> eratosthenes_sieve(T n) {
    if constexpr (std::is_signed_v<T>) {
        if (n < 0) {
            return {};
        }
    }

    const std::size_t limit = static_cast<std::size_t>(n);
    std::vector<bool> is_prime(limit + 1, true);
    is_prime[0] = false;
    if (limit >= 1) {
        is_prime[1] = false;
    }
    for (std::size_t i = 4; i <= limit; i += 2) {
        is_prime[i] = false;
    }
    for (std::size_t i = 3; i <= limit / i; i += 2) {
        if (!is_prime[i]) {
            continue;
        }
        const std::size_t step = i * 2;
        for (std::size_t j = i * i; j <= limit; j += step) {
            is_prime[j] = false;
            if (j > limit - step) {
                break;
            }
        }
    }
    return is_prime;
}

/**
 * エラトステネスの篩による素数列挙 O(n log log n)
 * n 以下の素数を昇順に列挙する
 *
 * @param n 上限
 * @return n 以下の素数を昇順に格納した vector
 */
template<Integral T>
std::vector<T> enumerate_primes(T n) {
    const std::vector<bool> is_prime = eratosthenes_sieve(n);
    std::vector<T> primes;
    for (std::size_t i = 2; i < is_prime.size(); ++i) {
        if (is_prime[i]) {
            primes.push_back(static_cast<T>(i));
        }
    }
    return primes;
}
