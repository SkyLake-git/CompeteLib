#pragma once
#include <bit>
#include <cassert>
#include <cmath>
#include <type_traits>
#include "./typings.hpp"

template<Arithmetic T>
constexpr T factorial(T a) {
    T r = 1;
    for (T i = a; i > 0; --i) r *= i;
    return r;
}

template<Arithmetic T>
constexpr T factorial_mod(T a, T mod) {
    T r = 1;
    for (T i = a; i > 0; --i) r = r * i % mod;
    return r;
}

// nPr
template<Arithmetic T>
constexpr T permutation(T n, T r) {
    T res = n;
    for (int i = 1; i < r; ++i) res *= n - i;
    return res;
}

// nCr
template<Arithmetic T>
constexpr T combination(T n, T r) {
    if (r < 0 || r > n) return 0;
    if (r > n - r) r = n - r;
    T res = 1;
    for (T i = 1; i <= r; ++i) res = res * (n - i + 1) / i;
    return res;
}

// n+1C2
template<Arithmetic T>
constexpr T partitions(T n) { return n * (n + 1) / 2; }

template<Integral T>
constexpr T sum_seq(T a, T l, T n) { return (a + l) * n / 2; }

// n の k 乗を整数型で求める (繰り返し2乗法)
template<Integral T, Integral U = T>
constexpr T powi(T n, U k) {
    if constexpr (std::is_signed_v < U >) assert(k >= 0);
    T res = 1;
    for (; k > 0; k >>= 1) {
        if (k & 1) res *= n;
        if (k > 1) n *= n;
    }
    return res;
}

// floor(log2(n)) (n > 0)
template<Integral T>
constexpr int log2i(T n) {
    assert(n > 0);
    return std::bit_width(static_cast<std::make_unsigned_t<T>>(n)) - 1;
}

// floor(log10(n)) (n > 0)
template<Integral T>
constexpr int log10i(T n) {
    assert(n > 0);
    int r = 0;
    for (; n >= T(10); n /= T(10)) ++r;
    return r;
}

template<Integral T>
T ceil_div(T a, T b) {
    if (b < 0) a = -a, b = -b;
    return a <= 0 ? a / b : (a - 1) / b + 1;
}

template<Arithmetic T>
bool is_inside_bounds(T x, T y, T w, T h) { return x >= 0 && y >= 0 && x < w && y < h; }

// bit の nbit 目が 1 かどうか判定する
// 0 <= nbit < 63
inline bool bit_has(long long bit, int nbit) {
    assert(0 <= nbit && nbit < 63);
    return bit & (1LL << nbit);
}

// bit の nbit 目を立てる
// 0 <= nbit < 63
inline long long bit_set(long long bit, int nbit) {
    assert(0 <= nbit && nbit < 63);
    return bit | (1LL << nbit);
}

// bit の nbit 目を 0 にする
// 0 <= nbit < 63
inline long long bit_reset(long long bit, int nbit) {
    assert(0 <= nbit && nbit < 63);
    return bit & ~(1LL << nbit);
}
