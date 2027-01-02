#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <functional>
#include <limits>
#include <random>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "algorithm.hpp"

namespace {
    TEST(AlgorithmTest, SlidingWindowBasic) {
        // Count subarrays with all elements <= 5 by checking prefix sums
        const std::vector<int> a = {1, 2, 3, 2, 1};
        std::vector<int> pref(a.size() + 1, 0);
        for (std::size_t i = 0; i < a.size(); ++i) {
            pref[i + 1] = pref[i] + a[i];
        }

        int max_len = 0;
        long long valid_subarrays = 0;
        sliding_window<int>(
            static_cast<int>(a.size()),
            [&](int l, int r) { return pref[r + 1] - pref[l] <= 5; },
            [&](int l, int r) {
                max_len = std::max(max_len, r - l);
                valid_subarrays += (r - l);
            }
        );

        EXPECT_EQ(max_len, 2);
        // [0,2), [1,3), [2,4), [3,5), [4,5) -> lengths 2, 2, 2, 2, 1 => sum 9
        EXPECT_EQ(valid_subarrays, 9);
    }

    TEST(AlgorithmTest, SlidingWindowEmptyAndNoneMatch) {
        int calls = 0;
        sliding_window<int>(
            0,
            [](int, int) { return true; },
            [&](int, int) { ++calls; }
        );
        EXPECT_EQ(calls, 0);

        std::vector<std::pair<int, int>> intervals;
        sliding_window<int>(
            4,
            [](int, int) { return false; },
            [&](int l, int r) { intervals.emplace_back(l, r); }
        );
        const std::vector<std::pair<int, int>> expected = {{0, 0}, {1, 1}, {2, 2}, {3, 3}};
        EXPECT_EQ(intervals, expected);
    }

    TEST(AlgorithmTest, SlidingWindowWithStateManagement) {
        // Include an element > limit (10) to exercise the `right == left` branch
        const std::vector<int> a = {2, 3, 10, 1, 4, 1};
        constexpr int limit = 5;
        int current_sum = 0;
        int add_calls = 0;
        int sub_calls = 0;
        std::vector<std::pair<int, int>> recorded;

        sliding_window<int>(
            static_cast<int>(a.size()),
            [&](int /*l*/, int r) { return current_sum + a[r] <= limit; },
            [&](int l, int r) { recorded.emplace_back(l, r); },
            [&](int r) {
                current_sum += a[r];
                ++add_calls;
            },
            [&](int l) {
                current_sum -= a[l];
                ++sub_calls;
            }
        );

        const std::vector<std::pair<int, int>> expected = {
            {0, 2}, // [2, 3]
            {1, 2}, // [3]
            {2, 2}, // empty (10 > 5)
            {3, 5}, // [1, 4]
            {4, 6}, // [4, 1]
            {5, 6}, // [1]
        };
        EXPECT_EQ(recorded, expected);
        EXPECT_EQ(current_sum, 0);
        EXPECT_EQ(add_calls, sub_calls);
    }

    TEST(AlgorithmTest, BisectReturnPair) {
        // Increasing: ok < ng
        auto [ok1, ng1] = bisect(0, 100, [](int x) { return x * x <= 50; });
        EXPECT_EQ(ok1, 7);
        EXPECT_EQ(ng1, 8);

        // Decreasing: ok > ng
        auto [ok2, ng2] = bisect(100, 0, [](int x) { return x * x >= 50; });
        EXPECT_EQ(ok2, 8);
        EXPECT_EQ(ng2, 7);

        // Adjacent initial bounds
        auto [ok3, ng3] = bisect(5, 6, [](int) { return true; });
        EXPECT_EQ(ok3, 5);
        EXPECT_EQ(ng3, 6);

        // Negative range
        auto [ok4, ng4] = bisect(-100, 100, [](int x) { return x <= -17; });
        EXPECT_EQ(ok4, -17);
        EXPECT_EQ(ng4, -16);

        // Large 64-bit bounds (overflow-safe midpoint)
        constexpr long long target = 3'000'000'000'000'000'000LL;
        auto [ok5, ng5] = bisect(
            2'000'000'000'000'000'000LL,
            4'000'000'000'000'000'000LL,
            [](long long x) { return x <= target; }
        );
        EXPECT_EQ(ok5, target);
        EXPECT_EQ(ng5, target + 1);
    }

    TEST(AlgorithmTest, BisectInPlaceOverload) {
        auto pred = [](int x) { return x <= 42; };
        using InPlaceFn = void (*)(int &, int &, decltype(pred) &&);
        InPlaceFn fn = &bisect<int, decltype(pred)>;

        int ok = 0;
        int ng = 100;
        fn(ok, ng, std::move(pred));
        EXPECT_EQ(ok, 42);
        EXPECT_EQ(ng, 43);
    }

    TEST(AlgorithmTest, EulerTourBasic) {
        /* Tree:
           0
          / \
         1   2
        / \
       3   4
    */
        const std::vector<std::vector<int>> adj = {
            {1, 2},
            {0, 3, 4},
            {0},
            {1},
            {1},
        };
        std::vector<int>
        pre, post;
        euler_tour<int>(
            0,
            [&](int u) -> const std::vector<int> & { return adj[u]; },
            [&](int u) { pre.push_back(u); },
            [&](int u) { post.push_back(u); }
        );

        EXPECT_EQ(pre, (std::vector<int>{0, 1, 3, 4, 2}));
        EXPECT_EQ(post, (std::vector<int>{3, 4, 1, 2, 0}));
    }

    TEST(AlgorithmTest, EulerTourSingleVertex) {
        const std::vector<std::vector<int>> adj = {{}};
        std::vector<int>
        pre, post;
        euler_tour<int>(
            0,
            [&](int u) -> const std::vector<int> & { return adj[u]; },
            [&](int u) { pre.push_back(u); },
            [&](int u) { post.push_back(u); }
        );
        EXPECT_EQ(pre, (std::vector<int>{0}));
        EXPECT_EQ(post, (std::vector<int>{0}));
    }

    TEST(AlgorithmTest, EulerTourWithInOutTimes) {
        const std::vector<std::vector<int>> adj = {
            {1, 2},
            {0, 3, 4},
            {0, 5},
            {1},
            {1},
            {2},
        };
        const int n = static_cast<int>(adj.size());
        std::vector<int> in(n, -1), out(n, -1);
        std::vector<int>
        pre, post;

        euler_tour<int>(
            n,
            0,
            [&](int u) -> const std::vector<int> & { return adj[u]; },
            [&](int u) { pre.push_back(u); },
            [&](int u) { post.push_back(u); },
            in,
            out
        );

        EXPECT_EQ(pre, (std::vector<int>{0, 1, 3, 4, 2, 5}));
        EXPECT_EQ(post, (std::vector<int>{3, 4, 1, 5, 2, 0}));

        // Subtree sizes: out[u] - in[u]
        EXPECT_EQ(out[0] - in[0], 6);
        EXPECT_EQ(out[1] - in[1], 3);
        EXPECT_EQ(out[2] - in[2], 2);
        EXPECT_EQ(out[3] - in[3], 1);
        EXPECT_EQ(out[4] - in[4], 1);
        EXPECT_EQ(out[5] - in[5], 1);

        // Ancestor check: 1 is ancestor of 3 and 4, not of 2 or 5
        EXPECT_TRUE(in[1] <= in[3] && out[3] <= out[1]);
        EXPECT_TRUE(in[1] <= in[4] && out[4] <= out[1]);
        EXPECT_FALSE(in[1] <= in[2] && out[2] <= out[1]);
        EXPECT_TRUE(in[2] <= in[5] && out[5] <= out[2]);
    }

    TEST(AlgorithmTest, RunLengthEncodeRangesAndStrings) {
        // Empty inputs
        EXPECT_TRUE(run_length_encode(std::string{}).empty());
        EXPECT_TRUE(run_length_encode(std::vector<int>{}).empty());
        EXPECT_TRUE(run_length_encode(std::string_view{}).empty());

        // std::string_view
        const auto rle_sv = run_length_encode(std::string_view{"aaabbc"});
        const std::vector<std::pair<char, long long>> expected_sv = {
            {'a', 3}, {'b', 2}, {'c', 1},
        };
        EXPECT_EQ(rle_sv, expected_sv);

        // std::string with custom Count type
        const auto rle_str = run_length_encode<int>(std::string{"zzzz"});
        EXPECT_EQ(rle_str, (std::vector<std::pair<char, int>>{{'z', 4}}));

        // std::vector<int> with custom Count type
        const std::vector<int> nums = {1, 1, 2, 3, 3, 3, 1};
        const auto rle_vec = run_length_encode<std::size_t>(nums);
        const std::vector<std::pair<int, std::size_t>> expected_vec = {
            {1, 2}, {2, 1}, {3, 3}, {1, 1},
        };
        EXPECT_EQ(rle_vec, expected_vec);

        // Custom predicate (case-insensitive char comparison)
        auto ci_eq = [](char a, char b) {
            return std::tolower(static_cast<unsigned char>(a)) ==
                   std::tolower(static_cast<unsigned char>(b));
        };
        const auto rle_ci = run_length_encode(std::string_view{"AaAbBB"}, ci_eq);
        EXPECT_EQ(rle_ci, (std::vector<std::pair<char, long long>>{{'A', 3}, {'b', 3}}));

        // std::ranges view
        const std::array<int, 6> arr = {2, 4, 3, 5, 7, 8};
        auto parity_view = arr | std::views::transform([](int x) { return x % 2; });
        const auto rle_view = run_length_encode(parity_view);
        EXPECT_EQ(rle_view, (std::vector<std::pair<int, long long>>{{0, 2}, {1, 3}, {0, 1}}));
    }

    TEST(AlgorithmTest, EnumerateDivisors) {
        EXPECT_TRUE(enumerate_divisors(-10).empty());
        EXPECT_TRUE(enumerate_divisors(0).empty());
        EXPECT_TRUE(enumerate_divisors(0ULL).empty());

        EXPECT_EQ(enumerate_divisors(1), (std::vector<int>{1}));
        EXPECT_EQ(enumerate_divisors(13), (std::vector<int>{1, 13}));
        EXPECT_EQ(enumerate_divisors(16), (std::vector<int>{1, 2, 4, 8, 16}));
        EXPECT_EQ(enumerate_divisors(36), (std::vector<int>{1, 2, 3, 4, 6, 9, 12, 18, 36}));
        EXPECT_EQ(enumerate_divisors(12ULL), (std::vector<unsigned long long>{1, 2, 3, 4, 6, 12}));

        // Large semiprime: 1000003 * 1000033 = 1000036000099
        constexpr long long p1 = 1'000'003LL;
        constexpr long long p2 = 1'000'033LL;
        EXPECT_EQ(enumerate_divisors(p1 * p2), (std::vector<long long>{1, p1, p2, p1 * p2}));
    }

    TEST(AlgorithmTest, EratosthenesSieveAndEnumeratePrimes) {
        EXPECT_TRUE(eratosthenes_sieve(-5).empty());
        EXPECT_EQ(eratosthenes_sieve(0), (std::vector<bool>{false}));
        EXPECT_EQ(eratosthenes_sieve(1), (std::vector<bool>{false, false}));
        EXPECT_EQ(eratosthenes_sieve(2), (std::vector<bool>{false, false, true}));
        EXPECT_EQ(eratosthenes_sieve(5), (std::vector<bool>{false, false, true, true, false, true}));

        EXPECT_TRUE(enumerate_primes(-1).empty());
        EXPECT_TRUE(enumerate_primes(0).empty());
        EXPECT_TRUE(enumerate_primes(1).empty());
        EXPECT_EQ(enumerate_primes(2), (std::vector<int>{2}));
        EXPECT_EQ(enumerate_primes(30), (std::vector<int>{2, 3, 5, 7, 11, 13, 17, 19, 23, 29}));
        EXPECT_EQ(enumerate_primes(100).size(), 25u);
        EXPECT_EQ(enumerate_primes(1000u).size(), 168u);

        // Cross-check sieve up to 2000 against trial division
        const auto is_prime = eratosthenes_sieve(2000);
        ASSERT_EQ(is_prime.size(), 2001u);
        for (int n = 0; n <= 2000; ++n) {
            bool expected = (n >= 2);
            for (int d = 2; d * d <= n && expected; ++d) {
                if (n % d == 0) expected = false;
            }
            EXPECT_EQ(is_prime[n], expected) << "Mismatch at n=" << n;
        }
    }

    TEST(AlgorithmTest, InversionNumber) {
        // Empty and single element
        EXPECT_EQ(inversion_number(std::vector<int>{}), 0);
        EXPECT_EQ(inversion_number(std::vector<int>{42}), 0);
        EXPECT_EQ(inversion_number(std::string_view{}), 0);
        EXPECT_EQ(inversion_number(std::string_view{"a"}), 0);

        // Basic permutations
        EXPECT_EQ(inversion_number(std::vector<int>{1, 2, 3, 4}), 0);
        EXPECT_EQ(inversion_number(std::vector<int>{4, 3, 2, 1}), 6);
        EXPECT_EQ(inversion_number(std::vector<int>{3, 1, 2}), 2);
        EXPECT_EQ(inversion_number(std::vector<int>{2, 4, 1, 3, 5}), 3);

        // Duplicates (strict inequality: equal pairs are not inversions)
        EXPECT_EQ(inversion_number(std::vector<int>{2, 2, 2, 2}), 0);
        EXPECT_EQ(inversion_number(std::vector<int>{2, 1, 2, 1}), 3);

        // Negative and large 64-bit integers (coordinate compression)
        const std::vector<long long> big = {
            1'000'000'000'000'000'000LL,
            -1'000'000'000'000'000'000LL,
            0LL,
            5'000'000'000LL,
            -5'000'000'000LL,
        };
        EXPECT_EQ(inversion_number(big), 6);

        // Strings and string_view
        EXPECT_EQ(inversion_number(std::string_view{"dcba"}), 6);
        EXPECT_EQ(inversion_number(std::string{"abac"}), 1);

        // Custom comparator (descending order counts i < j with a[i] < a[j])
        EXPECT_EQ(inversion_number(std::vector<int>{1, 2, 3}, std::greater<>{}), 3);
        EXPECT_EQ(inversion_number(std::vector<int>{3, 2, 1}, std::greater<>{}), 0);
        EXPECT_EQ(inversion_number(std::vector<int>{2, 1, 2, 1}, std::greater<>{}), 1);

        // std::ranges view
        const std::array<int, 5> arr = {5, 1, 4, 2, 3};
        auto negated = arr | std::views::transform([](int x) { return -x; });
        EXPECT_EQ(inversion_number(negated), 4);

        // Cross-check against O(n^2) brute force on random inputs
        std::mt19937 rng(123456);
        std::uniform_int_distribution<int> len_dist(0, 60);
        std::uniform_int_distribution<int> val_dist(-10, 10);
        for (int trial = 0; trial < 50; ++trial) {
            const int n = len_dist(rng);
            std::vector<int> a(n);
            for (int &x: a) {
                x = val_dist(rng);
            }
            long long brute = 0;
            for (int i = 0; i < n; ++i) {
                for (int j = i + 1; j < n; ++j) {
                    if (a[i] > a[j]) {
                        ++brute;
                    }
                }
            }
            EXPECT_EQ(inversion_number(a), brute) << "Mismatch on trial=" << trial;
        }
    }
} // namespace
