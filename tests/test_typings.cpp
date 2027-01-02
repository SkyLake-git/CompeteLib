#include <gtest/gtest.h>

#include <array>
#include <functional>
#include <list>
#include <string>
#include <string_view>
#include <vector>

#include "typings.hpp"

namespace {
    TEST(TypingsTest, ArithmeticConcepts) {
        static_assert(Arithmetic<int>);
        static_assert(Arithmetic<long long>);
        static_assert(Arithmetic<unsigned int>);
        static_assert(Arithmetic<double>);
        static_assert(Arithmetic<long double>);
        static_assert(!Arithmetic<std::string>);
        static_assert(!Arithmetic<void *>);

        static_assert(Integral<int>);
        static_assert(Integral<unsigned long long>);
        static_assert(Integral<bool>);
        static_assert(!Integral<double>);
        static_assert(!Integral<float>);

        static_assert(FloatingPoint<float>);
        static_assert(FloatingPoint<double>);
        static_assert(FloatingPoint<long double>);
        static_assert(!FloatingPoint<int>);
        static_assert(!FloatingPoint<long long>);

        SUCCEED();
    }

    TEST(TypingsTest, CallableFunctionPredicateConcepts) {
        auto add = [](int a, int b) -> int { return a + b; };
        auto is_even = [](int x) -> bool { return x % 2 == 0; };
        auto to_str = [](int x) -> std::string { return std::to_string(x); };

        static_assert(Callable<decltype(add), int, int>);
        static_assert(!Callable<decltype(add), int>);

        static_assert(Function<decltype(add), int, int, int>);
        static_assert(Function<decltype(add), long long, int, int>);
        static_assert(!Function<decltype(to_str), int, int>);

        static_assert(Predicate<decltype(is_even), int>);
        static_assert(!Predicate<decltype(to_str), int>);

        SUCCEED();
    }

    TEST(TypingsTest, RangeAndIterableConcepts) {
        static_assert(InputRange<std::vector<int>>);
        static_assert(InputRange<std::string>);
        static_assert(InputRange<std::string_view>);
        static_assert(!InputRange<int>);

        static_assert(NonCStringRange<std::vector<int>>);
        static_assert(NonCStringRange<std::string>);
        static_assert(NonCStringRange<std::string_view>);
        static_assert(NonCStringRange<int[4]>);
        static_assert(!NonCStringRange<char[5]>);
        static_assert(!NonCStringRange < const char(&)
        [5] >);

        static_assert(Iterable<std::vector<int>, int>);
        static_assert(Iterable<std::vector<int>, long long>);
        static_assert(Iterable<std::list<int>, int>);
        static_assert(Iterable < std::array < int, 3 >  , int>);
        static_assert(!Iterable<std::vector<std::string>, int>);
        static_assert(!Iterable<int, int>);

        SUCCEED();
    }

    TEST(TypingsTest, DistanceAlgoEnum) {
        EXPECT_NE(DistanceAlgo::Euclidean, DistanceAlgo::Manhattan);
    }
} // namespace
