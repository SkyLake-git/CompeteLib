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

    sorted_implicit_treap<int> st(std::vector<int>{3, 1, 2});
    EXPECT_EQ(st.to_vector(), (std::vector<int>{1, 2, 3}));

    EXPECT_EQ(enumerate_divisors(12), (std::vector<int>{1, 2, 3, 4, 6, 12}));
}

} // namespace
