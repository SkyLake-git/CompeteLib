#include <gtest/gtest.h>

#include <functional>
#include <iostream>

#include "compete"

namespace {

TEST(UmbrellaCompeteTest, AtCoderTypesAndInitializer) {
#ifndef COMPETE_ATCODER
    FAIL() << "COMPETE_ATCODER should be defined by compete header";
#endif

    // Type aliases from usings.hpp
    static_assert(std::is_same_v<ll, long long>);
    static_assert(std::is_same_v<ull, unsigned long long>);
    static_assert(std::is_same_v<ld, long double>);

    bigint a("123456789012345678901234567890");
    bigint b("987654321098765432109876543210");
    bigint sum = a + b;
    EXPECT_EQ(sum.get_str(), "1111111110111111111011111111100");

    frac f(2, 4);
    f.canonicalize();
    EXPECT_EQ(f.get_num(), 1);
    EXPECT_EQ(f.get_den(), 2);

    // GMP precision set by initializer.hpp
    EXPECT_GE(mpf_get_default_prec(), 256u);

    // std::cout formatting flags set by initializer.hpp
    EXPECT_TRUE((std::cout.flags() & std::ios_base::fixed) != 0);
    EXPECT_TRUE((std::cout.flags() & std::ios_base::boolalpha) != 0);
    EXPECT_EQ(std::cout.precision(), 15);

    // GNU pb_ds ordered_set
    ordered_set<int, std::less<int>> os;
    os.insert(30);
    os.insert(10);
    os.insert(20);
    EXPECT_EQ(*os.find_by_order(0), 10);
    EXPECT_EQ(*os.find_by_order(1), 20);
    EXPECT_EQ(*os.find_by_order(2), 30);
    EXPECT_EQ(os.order_of_key(25), 2u);

    // Core library functions accessible via compete
    EXPECT_EQ(factorial(5LL), 120LL);
    EXPECT_EQ(enumerate_primes(10), (std::vector<int>{2, 3, 5, 7}));
}

} // namespace
