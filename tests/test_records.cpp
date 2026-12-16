#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "records.hpp"

namespace {

TEST(RecordsTest, TripletConstructionAndComparison) {
    triplet<int, double, std::string> def;
    EXPECT_EQ(def.first, 0);
    EXPECT_DOUBLE_EQ(def.second, 0.0);
    EXPECT_EQ(def.third, "");

    triplet<int, int, int> a(1, 2, 3);
    triplet<int, int, int> b(1, 2, 3);
    triplet<int, int, int> c(1, 2, 4);
    triplet<int, int, int> d(1, 3, 0);
    triplet<int, int, int> e(2, 0, 0);

    EXPECT_EQ(a, b);
    EXPECT_NE(a, c);
    EXPECT_LT(a, c);
    EXPECT_LT(c, d);
    EXPECT_LT(d, e);
    EXPECT_GT(e, a);
    EXPECT_LE(a, b);
    EXPECT_GE(a, b);
}

TEST(RecordsTest, TripletComparators) {
    using T = triplet<int, int, int>;
    std::vector<T> v = {
        {1, 30, 200},
        {2, 10, 300},
        {3, 20, 100},
    };

    std::sort(v.begin(), v.end(), T::less_second{});
    EXPECT_EQ(v[0].second, 10);
    EXPECT_EQ(v[1].second, 20);
    EXPECT_EQ(v[2].second, 30);

    std::sort(v.begin(), v.end(), T::greater_second{});
    EXPECT_EQ(v[0].second, 30);
    EXPECT_EQ(v[1].second, 20);
    EXPECT_EQ(v[2].second, 10);

    std::sort(v.begin(), v.end(), T::less_third{});
    EXPECT_EQ(v[0].third, 100);
    EXPECT_EQ(v[1].third, 200);
    EXPECT_EQ(v[2].third, 300);

    std::sort(v.begin(), v.end(), T::greater_third{});
    EXPECT_EQ(v[0].third, 300);
    EXPECT_EQ(v[1].third, 200);
    EXPECT_EQ(v[2].third, 100);
}

TEST(RecordsTest, QuadrupletConstructionAndComparison) {
    quadruplet<int, int, int, std::string> def;
    EXPECT_EQ(def.first, 0);
    EXPECT_EQ(def.second, 0);
    EXPECT_EQ(def.third, 0);
    EXPECT_EQ(def.fourth, "");

    quadruplet<int, int, int, int> a(1, 2, 3, 4);
    quadruplet<int, int, int, int> b(1, 2, 3, 4);
    quadruplet<int, int, int, int> c(1, 2, 3, 5);
    quadruplet<int, int, int, int> d(1, 2, 4, 0);

    EXPECT_EQ(a, b);
    EXPECT_NE(a, c);
    EXPECT_LT(a, c);
    EXPECT_LT(c, d);
    EXPECT_GT(d, a);
}

} // namespace
