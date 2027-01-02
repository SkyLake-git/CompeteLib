#include <gtest/gtest.h>
#include <cstdint>
#include <limits>
#include <type_traits>

#include "numerics.hpp"

namespace {
    TEST(NumericsTest, Factorial) {
        EXPECT_EQ(factorial(0), 1);
        EXPECT_EQ(factorial(1), 1);
        EXPECT_EQ(factorial(5), 120);
        EXPECT_EQ(factorial(10), 3628800);
        EXPECT_EQ(factorial(20LL), 2432902008176640000LL);
        EXPECT_EQ(factorial(6ULL), 720ULL);
    }

    TEST(NumericsTest, FactorialMod) {
        constexpr long long MOD = 1'000'000'007LL;
        EXPECT_EQ(factorial_mod(0LL, MOD), 1LL);
        EXPECT_EQ(factorial_mod(1LL, MOD), 1LL);
        EXPECT_EQ(factorial_mod(5LL, MOD), 120LL);
        EXPECT_EQ(factorial_mod(10LL, 1000LL), 800LL);
        EXPECT_EQ(factorial_mod(13LL, MOD), 227020758LL);
        EXPECT_EQ(factorial_mod(100LL, 97LL), 0LL);
    }

    TEST(NumericsTest, Permutation) {
        EXPECT_EQ(permutation(5, 1), 5);
        EXPECT_EQ(permutation(5, 2), 20);
        EXPECT_EQ(permutation(5, 3), 60);
        EXPECT_EQ(permutation(5, 5), 120);
        EXPECT_EQ(permutation(10LL, 4LL), 5040LL);
        EXPECT_EQ(permutation(3, 5), 0);
    }

    TEST(NumericsTest, Combination) {
        EXPECT_EQ(combination(5, -1), 0);
        EXPECT_EQ(combination(5, 6), 0);
        EXPECT_EQ(combination(0, 0), 1);
        EXPECT_EQ(combination(5, 0), 1);
        EXPECT_EQ(combination(5, 5), 1);
        EXPECT_EQ(combination(5, 2), 10);
        EXPECT_EQ(combination(5, 3), 10);
        EXPECT_EQ(combination(10, 4), 210);
        EXPECT_EQ(combination(60LL, 30LL), 118264581564861424LL);

        // Pascal's identity
        for (int n = 1; n <= 12; ++n) {
            for (int r = 1; r < n; ++r) {
                EXPECT_EQ(combination(n, r), combination(n - 1, r - 1) + combination(n - 1, r));
            }
        }
    }

    TEST(NumericsTest, Partitions) {
        EXPECT_EQ(partitions(0), 0);
        EXPECT_EQ(partitions(1), 1);
        EXPECT_EQ(partitions(2), 3);
        EXPECT_EQ(partitions(10), 55);
        EXPECT_EQ(partitions(100'000LL), 5'000'050'000LL);
    }

    TEST(NumericsTest, SumSeq) {
        EXPECT_EQ(sum_seq(1, 10, 10), 55);
        EXPECT_EQ(sum_seq(2, 10, 5), 30);
        EXPECT_EQ(sum_seq(-5, 5, 11), 0);
        EXPECT_EQ(sum_seq(7, 7, 1), 7);
        EXPECT_EQ(sum_seq(1LL, 1'000'000LL, 1'000'000LL), 500'000'500'000LL);
    }

    TEST(NumericsTest, Powi) {
        static_assert(powi(2, 10) == 1024);
        static_assert(powi(10LL, 18) == 1'000'000'000'000'000'000LL);

        EXPECT_EQ(powi(2, 0), 1);
        EXPECT_EQ(powi(0, 0), 1);
        EXPECT_EQ(powi(0, 5), 0);
        EXPECT_EQ(powi(2, 1), 2);
        EXPECT_EQ(powi(2, 10), 1024);
        EXPECT_EQ(powi(2, 30), 1073741824);
        EXPECT_EQ(powi(3LL, 15LL), 14348907LL);
        EXPECT_EQ(powi(2LL, 62), 1LL << 62);
        EXPECT_EQ(powi(10LL, 18), 1'000'000'000'000'000'000LL);
        EXPECT_EQ(powi(2ULL, 63U), 1ULL << 63);
        EXPECT_EQ(powi(10ULL, 19), 10'000'000'000'000'000'000ULL);
        EXPECT_EQ(powi<long long>(2, 40), 1LL << 40);
        EXPECT_EQ(powi(-2, 3), -8);
        EXPECT_EQ(powi(-2, 4), 16);
        EXPECT_EQ(powi(-1, 0), 1);
        EXPECT_EQ(powi(-1, 1), -1);
        EXPECT_EQ(powi(1, 1'000'000'000), 1);

        static_assert(std::is_same_v<decltype(powi(2LL, 10)), long long>);
        static_assert(std::is_same_v<decltype(powi<long long>(2, 10)), long long>);
    }

    TEST(NumericsTest, Log2i) {
        static_assert(log2i(1) == 0);
        static_assert(log2i(1024) == 10);

        EXPECT_EQ(log2i(1), 0);
        EXPECT_EQ(log2i(2), 1);
        EXPECT_EQ(log2i(3), 1);
        EXPECT_EQ(log2i(4), 2);
        EXPECT_EQ(log2i(7), 2);
        EXPECT_EQ(log2i(8), 3);
        EXPECT_EQ(log2i(1023), 9);
        EXPECT_EQ(log2i(1024), 10);

        EXPECT_EQ(log2i(static_cast<std::int8_t>(127)), 6);
        EXPECT_EQ(log2i(static_cast<std::uint8_t>(255)), 7);
        EXPECT_EQ(log2i(static_cast<short>(1000)), 9);
        EXPECT_EQ(log2i(static_cast<unsigned short>(65535)), 15);
        EXPECT_EQ(log2i(std::numeric_limits<int>::max()), 30);
        EXPECT_EQ(log2i(std::numeric_limits<unsigned int>::max()), 31);
        EXPECT_EQ(log2i((1LL << 62) - 1), 61);
        EXPECT_EQ(log2i(1LL << 62), 62);
        EXPECT_EQ(log2i(std::numeric_limits<long long>::max()), 62);
        EXPECT_EQ(log2i(1ULL << 63), 63);
        EXPECT_EQ(log2i(std::numeric_limits<unsigned long long>::max()), 63);
    }

    TEST(NumericsTest, Log10i) {
        static_assert(log10i(1) == 0);
        static_assert(log10i(1000) == 3);

        EXPECT_EQ(log10i(1), 0);
        EXPECT_EQ(log10i(9), 0);
        EXPECT_EQ(log10i(10), 1);
        EXPECT_EQ(log10i(99), 1);
        EXPECT_EQ(log10i(100), 2);
        EXPECT_EQ(log10i(999), 2);
        EXPECT_EQ(log10i(1000), 3);

        EXPECT_EQ(log10i(static_cast<std::int8_t>(99)), 1);
        EXPECT_EQ(log10i(static_cast<std::int8_t>(100)), 2);
        EXPECT_EQ(log10i(static_cast<std::uint8_t>(255)), 2);
        EXPECT_EQ(log10i(static_cast<short>(9999)), 3);
        EXPECT_EQ(log10i(static_cast<unsigned short>(10000)), 4);
        EXPECT_EQ(log10i(999'999'999), 8);
        EXPECT_EQ(log10i(1'000'000'000), 9);
        EXPECT_EQ(log10i(std::numeric_limits<int>::max()), 9);
        EXPECT_EQ(log10i(std::numeric_limits<unsigned int>::max()), 9);

        for (int k = 0; k <= 18; ++k) {
            long long p = powi(10LL, k);
            EXPECT_EQ(log10i(p), k);
            if (p > 1) {
                EXPECT_EQ(log10i(p - 1), k - 1);
            }
        }
        EXPECT_EQ(log10i(std::numeric_limits<long long>::max()), 18);

        for (int k = 0; k <= 19; ++k) {
            unsigned long long p = powi(10ULL, k);
            EXPECT_EQ(log10i(p), k);
            if (p > 1) {
                EXPECT_EQ(log10i(p - 1), k - 1);
            }
        }
        EXPECT_EQ(log10i(std::numeric_limits<unsigned long long>::max()), 19);
    }

    TEST(NumericsTest, CeilDiv) {
        EXPECT_EQ(ceil_div(0, 3), 0);
        EXPECT_EQ(ceil_div(6, 3), 2);
        EXPECT_EQ(ceil_div(7, 3), 3);
        EXPECT_EQ(ceil_div(8, 3), 3);
        EXPECT_EQ(ceil_div(9, 3), 3);

        EXPECT_EQ(ceil_div(-6, 3), -2);
        EXPECT_EQ(ceil_div(-7, 3), -2);
        EXPECT_EQ(ceil_div(-1, 3), 0);

        EXPECT_EQ(ceil_div(7, -3), -2);
        EXPECT_EQ(ceil_div(6, -3), -2);
        EXPECT_EQ(ceil_div(-7, -3), 3);
        EXPECT_EQ(ceil_div(-6, -3), 2);

        EXPECT_EQ(ceil_div(1'000'000'000'001LL, 1'000'000LL), 1'000'001LL);
    }

    TEST(NumericsTest, IsInsideBounds) {
        EXPECT_TRUE(is_inside_bounds(0, 0, 5, 4));
        EXPECT_TRUE(is_inside_bounds(4, 3, 5, 4));
        EXPECT_TRUE(is_inside_bounds(2, 1, 5, 4));

        EXPECT_FALSE(is_inside_bounds(-1, 0, 5, 4));
        EXPECT_FALSE(is_inside_bounds(0, -1, 5, 4));
        EXPECT_FALSE(is_inside_bounds(5, 0, 5, 4));
        EXPECT_FALSE(is_inside_bounds(0, 4, 5, 4));
        EXPECT_FALSE(is_inside_bounds(0, 0, 0, 4));

        EXPECT_TRUE(is_inside_bounds(0.5, 2.9, 5.0, 3.0));
        EXPECT_FALSE(is_inside_bounds(5.0, 2.9, 5.0, 3.0));
    }

    TEST(NumericsTest, BitOperations) {
        long long mask = 0;
        EXPECT_FALSE(bit_has(mask, 0));
        EXPECT_FALSE(bit_has(mask, 62));

        mask = bit_set(mask, 0);
        EXPECT_TRUE(bit_has(mask, 0));
        EXPECT_EQ(mask, 1LL);

        mask = bit_set(mask, 5);
        EXPECT_TRUE(bit_has(mask, 5));
        EXPECT_EQ(mask, 33LL);

        // Setting an already-set bit is idempotent
        EXPECT_EQ(bit_set(mask, 5), mask);

        mask = bit_set(mask, 62);
        EXPECT_TRUE(bit_has(mask, 62));

        mask = bit_reset(mask, 5);
        EXPECT_FALSE(bit_has(mask, 5));
        EXPECT_TRUE(bit_has(mask, 0));
        EXPECT_TRUE(bit_has(mask, 62));

        // Resetting an already-clear bit is idempotent
        EXPECT_EQ(bit_reset(mask, 5), mask);

        mask = bit_reset(mask, 62);
        mask = bit_reset(mask, 0);
        EXPECT_EQ(mask, 0LL);
    }
} // namespace
