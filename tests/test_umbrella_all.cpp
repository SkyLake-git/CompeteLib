#include <gtest/gtest.h>

#include "all"
#include "search.hpp"

namespace {
    TEST(UmbrellaAllTest, AllHeadersComposeCleanly) {
        EXPECT_EQ(base_convert("15", 10, 2), "1111");

        union_find uf(4);
        EXPECT_TRUE(uf.unite(0, 1));
        EXPECT_TRUE(uf.same(0, 1));

        kd_tree<int> kd;
        kd.add_point(vec2i(1, 2));
        kd.add_point(vec2i(5, 6));
        const auto nearest = kd.get_nearest<Manhattan>(vec2i(0, 0));
        ASSERT_TRUE(nearest.has_value());
        EXPECT_EQ(*nearest, 0u);

        std::vector<std::vector<graph::edge<int>>> g(2);
        g[0].emplace_back(0, 1, 1);
        g[1].emplace_back(1, 0, 1);
        EXPECT_EQ(graph::directed::detect_cycle(g).size(), 2u);

        implicit_treap<int> tr(std::vector<int>{1, 2, 3});
        tr.reverse();
        EXPECT_EQ(tr.to_vector(), (std::vector<int>{3, 2, 1}));

        constexpr auto add_op = [](long long a, long long b) { return std::min(a, b); };
        constexpr auto add_e = []() { return INF_LL; };
        constexpr auto add_map = [](long long f, long long x) { return x == INF_LL ? x : x + f; };
        constexpr auto add_cmp = [](long long f, long long g) { return f + g; };
        constexpr auto add_id = []() { return 0LL; };
        implicit_treap < long long, add_op, add_e, long long, add_map, add_cmp, add_id > ltr(std::vector<long long>{5, 2, 8});
        ltr.apply(0, 2, 3);
        EXPECT_EQ(ltr.all_prod(), 5);

        implicit_treap_beats<long long> btr(std::vector<long long>{10, 4, 8});
        btr.chmin(0, 3, 6);
        EXPECT_EQ(btr.all_sum(), 16);
        EXPECT_EQ(btr.all_max(), 6);

        sorted_implicit_treap<int> st(std::vector<int>{3, 1, 2});
        EXPECT_EQ(st.to_vector(), (std::vector<int>{1, 2, 3}));

        EXPECT_EQ(enumerate_divisors(12), (std::vector<int>{1, 2, 3, 4, 6, 12}));
    }
} // namespace
