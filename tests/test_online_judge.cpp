#include <gtest/gtest.h>

#include <iostream>
#include <sstream>
#include <string>

#include "debug.hpp"
#include "utils.hpp"
#include "meta_heuristics.hpp"

namespace {
    TEST(OnlineJudgeModeTest, DebugIsDisabledAndNoOp) {
        EXPECT_TRUE(IS_ONLINE_JUDGE);

        std::ostringstream captured;
        auto *old_buf = std::cerr.rdbuf(captured.rdbuf());

        int x = 42;
        int arr[2] = {1, 2};
        dbg(x);
        dbgarr(arr, 2);

        std::cerr.rdbuf(old_buf);
        EXPECT_TRUE(captured.str().empty());
    }

    TEST(OnlineJudgeModeTest, FormatPatchedUsesStdVformat) {
        EXPECT_EQ(format_patched("{} + {} = {}", 2, 3, 5), "2 + 3 = 5");
    }

    TEST(OnlineJudgeModeTest, MetaHeuristicsAnalyticsDisabledByDefault) {
        simulated_annealing<int> sa(100.0, 1.0, 1000);
        EXPECT_FALSE(sa.analytics_enabled);
        EXPECT_TRUE(sa.should_accept(10, 20));
        EXPECT_FALSE(sa.should_accept(1'000'000, 0));
        EXPECT_TRUE(sa.sa_analytics.empty());

        std::ostringstream captured;
        auto *old_buf = std::cerr.rdbuf(captured.rdbuf());
        sa.print_analytics();
        std::cerr.rdbuf(old_buf);
        EXPECT_NE(captured.str().find("analytics disabled"), std::string::npos);
    }
} // namespace
