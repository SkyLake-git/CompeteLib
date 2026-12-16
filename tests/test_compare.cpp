#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "compare.hpp"

namespace {

TEST(CompareTest, LessPairSecond) {
    std::vector<std::pair<std::string, int>> v = {
        {"c", 30},
        {"a", 10},
        {"b", 20},
    };
    std::sort(v.begin(), v.end(), record_cmp::less_pair_second{});
    EXPECT_EQ(v[0], (std::pair<std::string, int>{"a", 10}));
    EXPECT_EQ(v[1], (std::pair<std::string, int>{"b", 20}));
    EXPECT_EQ(v[2], (std::pair<std::string, int>{"c", 30}));
}

TEST(CompareTest, GreaterPairSecond) {
    std::vector<std::pair<std::string, int>> v = {
        {"a", 10},
        {"c", 30},
        {"b", 20},
    };
    std::sort(v.begin(), v.end(), record_cmp::greater_pair_second{});
    EXPECT_EQ(v[0], (std::pair<std::string, int>{"c", 30}));
    EXPECT_EQ(v[1], (std::pair<std::string, int>{"b", 20}));
    EXPECT_EQ(v[2], (std::pair<std::string, int>{"a", 10}));
}

TEST(CompareTest, GreaterPairFirstElse) {
    std::vector<std::pair<int, int>> v = {
        {1, 5},
        {3, 10},
        {3, 2},
        {2, 8},
        {1, 1},
    };
    std::sort(v.begin(), v.end(), record_cmp::greater_pair_first_else{});

    const std::vector<std::pair<int, int>> expected = {
        {3, 2},
        {3, 10},
        {2, 8},
        {1, 1},
        {1, 5},
    };
    EXPECT_EQ(v, expected);
}

} // namespace
