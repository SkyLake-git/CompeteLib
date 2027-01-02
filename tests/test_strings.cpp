#include <gtest/gtest.h>

#include <string>

#include "strings.hpp"

namespace {
    TEST(StringsTest, BaseConvertZero) {
        EXPECT_EQ(base_convert("0", 10, 2), "0");
        EXPECT_EQ(base_convert("0", 2, 10), "0");
        EXPECT_EQ(base_convert("0", 8, 9), "0");
        EXPECT_EQ(base_convert("000", 10, 2), "0");
    }

    TEST(StringsTest, BaseConvertCommonBases) {
        EXPECT_EQ(base_convert("10", 10, 2), "1010");
        EXPECT_EQ(base_convert("1010", 2, 10), "10");
        EXPECT_EQ(base_convert("255", 10, 2), "11111111");
        EXPECT_EQ(base_convert("11111111", 2, 8), "377");
        EXPECT_EQ(base_convert("377", 8, 10), "255");
        EXPECT_EQ(base_convert("21", 8, 9), "18");
        EXPECT_EQ(base_convert("12345", 10, 10), "12345");
    }

    TEST(StringsTest, BaseConvertLarge64Bit) {
        // 2^40 = 1099511627776
        const std::string bin = "1" + std::string(40, '0');
        EXPECT_EQ(base_convert(bin, 2, 10), "1099511627776");
        EXPECT_EQ(base_convert("1099511627776", 10, 2), bin);
        EXPECT_EQ(base_convert("1099511627776", 10, 8), "20000000000000");
    }
} // namespace
