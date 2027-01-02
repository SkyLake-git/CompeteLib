#include <gtest/gtest.h>

#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "records.hpp"
#include "debug.hpp"

namespace {
    struct CustomPrintable {
        int id;

        friend std::ostream &operator<<(std::ostream &os, const CustomPrintable &c) {
            return os << "Custom#" << c.id;
        }
    };

    template<typename T>
    std::string render(const T &val) {
        std::ostringstream oss;
        debug_detail::write(oss, val);
        return oss.str();
    }

    TEST(DebugTest, LocalModeFlag) {
        EXPECT_FALSE(IS_ONLINE_JUDGE);
    }

    TEST(DebugTest, WritePrimitivesAndStrings) {
        EXPECT_EQ(render(42), "42");
        EXPECT_EQ(render(true), "true");
        EXPECT_EQ(render(false), "false");
        EXPECT_EQ(render('x'), "'x'");
        EXPECT_EQ(render(nullptr), "nullptr");
        EXPECT_EQ(render(std::string("hello")), "\"hello\"");
        EXPECT_EQ(render("a\"b\\c"), "\"a\\\"b\\\\c\"");
    }

    TEST(DebugTest, WriteRecordsTuplesOptionalsVariantsPointers) {
        EXPECT_EQ(render(std::pair<int, std::string>{1, "a"}), "(1, \"a\")");
        EXPECT_EQ(render(triplet<int, int, int>{1, 2, 3}), "(1, 2, 3)");
        EXPECT_EQ(render(quadruplet<int, int, int, int>{1, 2, 3, 4}), "(1, 2, 3, 4)");
        EXPECT_EQ(render(std::tuple<int, bool, char>{7, true, 'z'}), "(7, true, 'z')");

        EXPECT_EQ(render(std::optional<int>{99}), "Some(99)");
        EXPECT_EQ(render(std::optional<int>{}), "None");

        std::variant<int, std::string> v = 123;
        EXPECT_EQ(render(v), "123");
        v = std::string("hi");
        EXPECT_EQ(render(v), "\"hi\"");
        EXPECT_EQ(render(std::monostate{}), "monostate");

        int x = 55;
        int *ptr = &x;
        int *null_ptr = nullptr;
        EXPECT_EQ(render(ptr), "55");
        EXPECT_EQ(render(null_ptr), "nullptr");

        EXPECT_EQ(render(CustomPrintable{7}), "Custom#7");
    }

    TEST(DebugTest, WriteRangesAndNestedContainers) {
        EXPECT_EQ(render(std::vector<int>{}), "[]");
        EXPECT_EQ(render(std::vector<int>{1, 2, 3}), "[\n  1,\n  2,\n  3\n]");
        const std::vector<std::vector<int>> mat = {{1, 2}, {3}};
        EXPECT_EQ(render(mat), "[\n  [\n    1,\n    2\n  ],\n  [\n    3\n  ]\n]");
    }

    TEST(DebugTest, DbgAndDbgarrMacrosWriteToCerr) {
        std::ostringstream captured;
        auto *old_buf = std::cerr.rdbuf(captured.rdbuf());

        const int a = 10;
        const std::string s = "ok";
        dbg(a, s);

        const int arr[3] = {4, 5, 6};
        dbgarr(arr, 3);

        std::cerr.rdbuf(old_buf);

        const std::string out = captured.str();
        EXPECT_NE(out.find("a, s = 10, \"ok\"\n"), std::string::npos);
        EXPECT_NE(out.find("arr = [\n  4,\n  5,\n  6\n]\n"), std::string::npos);
    }
} // namespace
