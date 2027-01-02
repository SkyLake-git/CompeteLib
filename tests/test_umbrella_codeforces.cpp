#include <gtest/gtest.h>

#include <iostream>

#include "codeforces"

namespace {
    TEST(UmbrellaCodeforcesTest, MacrosTypesAndInitializer) {
#ifndef COMPETE_CODEFORCES
        FAIL() << "COMPETE_CODEFORCES should be defined by codeforces header";
#endif
#ifdef COMPETE_ATCODER
        FAIL() << "COMPETE_ATCODER should not be defined by codeforces header";
#endif

        static_assert(std::is_same_v<ll, long long>);
        static_assert(std::is_same_v<ull, unsigned long long>);
        static_assert(std::is_same_v<ld, long double>);

        EXPECT_TRUE((std::cout.flags() & std::ios_base::fixed) != 0);
        EXPECT_TRUE((std::cout.flags() & std::ios_base::boolalpha) != 0);
        EXPECT_EQ(std::cout.precision(), 15);

        EXPECT_EQ(combination(10LL, 3LL), 120LL);
        EXPECT_EQ(run_length_encode(std::string{"aabb"}), (std::vector<std::pair<char, long long>>{{'a', 2}, {'b', 2}}));
    }
} // namespace
