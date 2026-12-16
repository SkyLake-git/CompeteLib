#include <gtest/gtest.h>

#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "utils.hpp"

namespace {

TEST(UtilsTest, Constants) {
    EXPECT_EQ(INF_INT, 0x3f3f3f3f);
    EXPECT_EQ(INF_LL, 0x3f3f3f3f3f3f3f3fLL);
    EXPECT_EQ(E5, 100'000);
    EXPECT_EQ(E6, 1'000'000);
    EXPECT_EQ(E7, 10'000'000);
    EXPECT_EQ(E8, 100'000'000);
    EXPECT_EQ(E9, 1'000'000'000);
    EXPECT_EQ(E18, 1'000'000'000'000'000'000LL);
}

TEST(UtilsTest, MemoryFillAndCastMacros) {
    int arr[4];
    zerofill(arr);
    for (int x: arr) EXPECT_EQ(x, 0);

    nonefill(arr);
    for (int x: arr) EXPECT_EQ(x, -1);

    inffill(arr);
    for (int x: arr) EXPECT_EQ(x, INF_INT);

    EXPECT_EQ(cast(3.9, int), 3);
    EXPECT_EQ(cint(7.8), 7);

    using ll = long long;
    EXPECT_EQ(cll(42), 42LL);

    auto f = noop;
    f();
    f(1, "hello", 3.14);
}

TEST(UtilsTest, IoMacros) {
    using namespace std;
    std::ostringstream oss;
    auto *old_cout = std::cout.rdbuf(oss.rdbuf());
    Yes;
    No;
    std::cout.rdbuf(old_cout);
    EXPECT_EQ(oss.str(), "Yes\nNo\n");

    std::istringstream iss("10 20 30");
    auto *old_cin = std::cin.rdbuf(iss.rdbuf());
    vin(vals, int, 3);
    std::cin.rdbuf(old_cin);
    EXPECT_EQ(vals, (std::vector<int>{10, 20, 30}));
}

TEST(UtilsTest, StopwatchAndTimer) {
    stopwatch sw;
    std::this_thread::sleep_for(std::chrono::milliseconds(15));
    EXPECT_GE(sw.elapsed_ms(), 10);
    sw.reset();
    EXPECT_LT(sw.elapsed_ms(), 100);

    timer::start(10000);
    EXPECT_FALSE(timer::is_timeout());
    timer::reset();
    EXPECT_FALSE(timer::is_timeout());

    timer::start(0);
    EXPECT_TRUE(timer::is_timeout());
}

TEST(UtilsTest, RandomGenerators) {
    for (int i = 0; i < 100; ++i) {
        const auto v = randl_range(10ULL, 20ULL);
        EXPECT_GE(v, 10ULL);
        EXPECT_LE(v, 20ULL);

        const auto vi = randi_range(5U, 15U);
        EXPECT_GE(vi, 5U);
        EXPECT_LE(vi, 15U);

        const auto vf = randf();
        EXPECT_GE(vf, 0.0L);
        EXPECT_LE(vf, 1.0L);
    }

    EXPECT_EQ(randl_range(7ULL, 7ULL), 7ULL);
    EXPECT_EQ(randi_range(9U, 9U), 9U);
}

TEST(UtilsTest, ChmaxAndChmin) {
    int a = 5;
    EXPECT_FALSE(chmax(a, 5));
    EXPECT_EQ(a, 5);
    EXPECT_FALSE(chmax(a, 3));
    EXPECT_EQ(a, 5);
    EXPECT_TRUE(chmax(a, 10));
    EXPECT_EQ(a, 10);

    int b = 5;
    EXPECT_FALSE(chmin(b, 5));
    EXPECT_EQ(b, 5);
    EXPECT_FALSE(chmin(b, 8));
    EXPECT_EQ(b, 5);
    EXPECT_TRUE(chmin(b, 2));
    EXPECT_EQ(b, 2);
}

TEST(UtilsTest, RangeBfsAndRangeMidBfs) {
    auto collect = [](std::generator<int> gen) {
        std::vector<int> out;
        for (int x: gen) out.push_back(x);
        return out;
    };

    EXPECT_EQ(collect(range_bfs(0, 4, 2)), (std::vector<int>{2, 3, 1, 4, 0}));
    EXPECT_EQ(collect(range_bfs(0, 3, 0)), (std::vector<int>{0, 1, 2, 3}));
    EXPECT_EQ(collect(range_bfs(0, 3, 3)), (std::vector<int>{3, 2, 1, 0}));
    EXPECT_EQ(collect(range_bfs(5, 5, 5)), (std::vector<int>{5}));
    EXPECT_EQ(collect(range_bfs(-2, 2, 0)), (std::vector<int>{0, 1, -1, 2, -2}));

    EXPECT_EQ(collect(range_mid_bfs(0, 4)), (std::vector<int>{2, 3, 1, 4, 0}));
    EXPECT_EQ(collect(range_mid_bfs(0, 3)), (std::vector<int>{1, 2, 0, 3}));
    EXPECT_EQ(collect(range_mid_bfs(7, 7)), (std::vector<int>{7}));
}

TEST(UtilsTest, JoinStrings) {
    EXPECT_EQ(join(",", {"only"}), "only");
    EXPECT_EQ(join(", ", {"a", "b", "c"}), "a, b, c");
    EXPECT_EQ(join("", {"x", "y", "z"}), "xyz");
}

TEST(UtilsTest, IntersectsRange) {
    EXPECT_TRUE(intersects_range(1, 5, 3, 7));
    EXPECT_TRUE(intersects_range(3, 7, 1, 5));
    EXPECT_TRUE(intersects_range(1, 5, 5, 9));  // touching endpoint
    EXPECT_TRUE(intersects_range(1, 10, 3, 6)); // containment
    EXPECT_TRUE(intersects_range(-5, -1, -3, 2));

    EXPECT_FALSE(intersects_range(1, 4, 5, 9));
    EXPECT_FALSE(intersects_range(5, 9, 1, 4));
    EXPECT_FALSE(intersects_range(-10, -5, -4, 0));
}

TEST(UtilsTest, FormatPatchedAndPercentage) {
    EXPECT_EQ(format_patched("x={}, y={}", 3, "ok"), "x=3, y=ok");
    EXPECT_EQ(format_patched("{:.2f}", 3.14159), "3.14");
    EXPECT_EQ(format_percentage(0.0), "0.0%");
    EXPECT_EQ(format_percentage(0.5), "50.0%");
    EXPECT_EQ(format_percentage(0.1234), "12.3%");
    EXPECT_EQ(format_percentage(1.0), "100.0%");
}

TEST(UtilsTest, GetenvHelpersAndHyperparameterMacros) {
    constexpr const char *kIntEnv = "COMPETELIB_TEST_INT";
    constexpr const char *kLlEnv = "COMPETELIB_TEST_LL";
    constexpr const char *kDblEnv = "COMPETELIB_TEST_DBL";

    unsetenv(kIntEnv);
    unsetenv(kLlEnv);
    unsetenv(kDblEnv);

    EXPECT_EQ(getenv_int(kIntEnv, 42), 42);
    EXPECT_EQ(getenv_ll(kLlEnv, 1234567890123LL), 1234567890123LL);
    EXPECT_DOUBLE_EQ(getenv_double(kDblEnv, 2.75), 2.75);

    setenv(kIntEnv, "-17", 1);
    setenv(kLlEnv, "9876543210987", 1);
    setenv(kDblEnv, "3.125", 1);

    EXPECT_EQ(getenv_int(kIntEnv, 0), -17);
    EXPECT_EQ(getenv_ll(kLlEnv, 0LL), 9876543210987LL);
    EXPECT_DOUBLE_EQ(getenv_double(kDblEnv, 0.0), 3.125);

    hyperparameter_int(hp_i, kIntEnv, 0);
    hyperparameter_ll(hp_l, kLlEnv, 0LL);
    hyperparameter_double(hp_d, kDblEnv, 0.0);
    EXPECT_EQ(hp_i, -17);
    EXPECT_EQ(hp_l, 9876543210987LL);
    EXPECT_DOUBLE_EQ(hp_d, 3.125);

    unsetenv(kIntEnv);
    unsetenv(kLlEnv);
    unsetenv(kDblEnv);
}

} // namespace
