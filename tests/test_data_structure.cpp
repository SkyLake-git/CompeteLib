#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <random>
#include <stdexcept>
#include <vector>

#include "data_structure.hpp"

namespace {

std::vector<unsigned int> sorted(std::vector<unsigned int> v) {
    std::sort(v.begin(), v.end());
    return v;
}

TEST(UnionFindTest, BasicOperations) {
    union_find empty_uf;
    EXPECT_TRUE(empty_uf.groups().empty());

    union_find uf(6);
    for (int i = 0; i < 6; ++i) {
        EXPECT_EQ(uf.find(i), i);
        EXPECT_EQ(uf.size(i), 1);
        EXPECT_TRUE(uf.same(i, i));
    }
    EXPECT_FALSE(uf.same(0, 1));

    EXPECT_TRUE(uf.unite(0, 1));
    EXPECT_FALSE(uf.unite(0, 1)); // already united
    EXPECT_TRUE(uf.same(0, 1));
    EXPECT_EQ(uf.size(0), 2);
    EXPECT_EQ(uf.size(1), 2);

    EXPECT_TRUE(uf.unite(2, 3));
    EXPECT_TRUE(uf.unite(3, 4));
    EXPECT_TRUE(uf.same(2, 4));
    EXPECT_EQ(uf.size(2), 3);

    auto g = uf.groups();
    std::sort(g.begin(), g.end());
    const std::vector<std::vector<int>> expected = {{0, 1}, {2, 3, 4}, {5}};
    EXPECT_EQ(g, expected);

    EXPECT_TRUE(uf.unite(1, 4));
    EXPECT_EQ(uf.size(0), 5);
    EXPECT_TRUE(uf.same(0, 2));
}

TEST(UnionFindTest, RandomizedStressAgainstNaive) {
    constexpr int n = 60;
    std::mt19937 rng(42);
    union_find uf(n);
    std::vector<int> color(n);
    std::iota(color.begin(), color.end(), 0);

    for (int step = 0; step < 300; ++step) {
        const int u = static_cast<int>(rng() % n);
        const int v = static_cast<int>(rng() % n);
        const bool expected_same = (color[u] == color[v]);
        EXPECT_EQ(uf.same(u, v), expected_same);

        const bool merged = uf.unite(u, v);
        EXPECT_EQ(merged, !expected_same);
        if (!expected_same) {
            const int old_c = color[v];
            const int new_c = color[u];
            for (int i = 0; i < n; ++i) {
                if (color[i] == old_c) color[i] = new_c;
            }
        }
    }

    for (int i = 0; i < n; ++i) {
        int cnt = 0;
        for (int j = 0; j < n; ++j) {
            EXPECT_EQ(uf.same(i, j), color[i] == color[j]);
            if (color[j] == color[i]) ++cnt;
        }
        EXPECT_EQ(uf.size(i), cnt);
    }
}

TEST(KdTreeTest, EmptyAndNegativeRange) {
    kd_tree<int> tree;
    EXPECT_TRUE(tree.empty());
    EXPECT_EQ(tree.size(), 0u);
    tree.build();

    EXPECT_TRUE(tree.query_range<Euclidean>(vec2i(0, 0), 10).empty());
    EXPECT_TRUE(tree.query_range<Manhattan>(vec2i(0, 0), 10).empty());
    EXPECT_TRUE(tree.query_range_nearest<Euclidean>(vec2i(0, 0), 10).empty());
    EXPECT_FALSE(tree.get_range_nearest<Euclidean>(vec2i(0, 0), 10).has_value());
    EXPECT_TRUE(tree.query_nearest<Euclidean>(vec2i(0, 0)).empty());
    EXPECT_FALSE(tree.get_nearest<Euclidean>(vec2i(0, 0)).has_value());

    const unsigned int id = tree.add_point(vec2i(3, 4));
    EXPECT_EQ(id, 0u);
    EXPECT_FALSE(tree.empty());
    EXPECT_EQ(tree.size(), 1u);
    EXPECT_EQ(tree.get_point(0), vec2i(3, 4));
    EXPECT_THROW((void)tree.get_point(1), std::out_of_range);

    // Negative range always returns empty / nullopt
    EXPECT_TRUE(tree.query_range<Euclidean>(vec2i(3, 4), -1).empty());
    EXPECT_TRUE(tree.query_range_nearest<Manhattan>(vec2i(3, 4), -1).empty());
    EXPECT_FALSE(tree.get_range_nearest<Manhattan>(vec2i(3, 4), -1).has_value());
}

TEST(KdTreeTest, TiesAndExactBoundaries) {
    kd_tree<int> tree;
    // 4 points equidistant from origin: (1,0), (-1,0), (0,1), (0,-1)
    tree.add_point(vec2i(1, 0));  // 0
    tree.add_point(vec2i(-1, 0)); // 1
    tree.add_point(vec2i(0, 1));  // 2
    tree.add_point(vec2i(0, -1)); // 3
    tree.add_point(vec2i(1, 1));  // 4: Eucl^2 = 2, Manh = 2

    EXPECT_EQ(sorted(tree.query_nearest<Euclidean>(vec2i(0, 0))), (std::vector<unsigned int>{0, 1, 2, 3}));
    EXPECT_EQ(sorted(tree.query_nearest<Manhattan>(vec2i(0, 0))), (std::vector<unsigned int>{0, 1, 2, 3}));

    EXPECT_EQ(sorted(tree.query_range<Euclidean>(vec2i(0, 0), 1)), (std::vector<unsigned int>{0, 1, 2, 3}));
    EXPECT_EQ(sorted(tree.query_range<Manhattan>(vec2i(0, 0), 2)), (std::vector<unsigned int>{0, 1, 2, 3, 4}));

    EXPECT_EQ(sorted(tree.query_range_nearest<Euclidean>(vec2i(0, 0), 1)), (std::vector<unsigned int>{0, 1, 2, 3}));
    EXPECT_TRUE(tree.query_range_nearest<Euclidean>(vec2i(0, 0), 0).empty());

    const auto one = tree.get_range_nearest<Manhattan>(vec2i(0, 0), 1);
    ASSERT_TRUE(one.has_value());
    EXPECT_LT(*one, 4u);
}

TEST(KdTreeTest, DynamicInsertAndScapegoatRebalance) {
    kd_tree<int> tree;
    std::vector<vec2i> pts;

    // Initial build
    for (int i = 0; i < 10; ++i) {
        vec2i p(i, i * 2);
        pts.push_back(p);
        tree.add_point(p);
    }
    tree.build();

    // Skewed monotonic insertions after build to trigger incremental insert_one & rebuild_subtree
    for (int i = 10; i < 80; ++i) {
        vec2i p(i * 3, i * 3 + (i % 5));
        pts.push_back(p);
        tree.add_point(p);
        // Query every step so pending stays small (size 1) and goes through insert_one
        const auto nearest = tree.get_nearest<Manhattan>(p);
        ASSERT_TRUE(nearest.has_value());
        EXPECT_EQ(tree.get_point(*nearest), p);
    }

    // Verify range query against brute force
    const vec2i query(100, 102);
    const int range = 25;
    std::vector<unsigned int> expected;
    for (unsigned int i = 0; i < pts.size(); ++i) {
        if (calc_vec_distance<Euclidean, int, long long>(query, pts[i]) <= 1LL * range * range) {
            expected.push_back(i);
        }
    }
    EXPECT_EQ(sorted(tree.query_range<Euclidean>(query, range)), expected);
}

template<DistanceAlgo Algo>
void RunRandomizedKdTreeCheck() {
    std::mt19937 rng(Algo == Euclidean ? 12345 : 67890);
    std::uniform_int_distribution<int> coord(-30, 30);
    std::uniform_int_distribution<int> rad_dist(0, 25);

    kd_tree<int> tree;
    std::vector<vec2i> pts;

    for (int phase = 0; phase < 4; ++phase) {
        const int add_cnt = (phase == 0) ? 40 : 10;
        for (int i = 0; i < add_cnt; ++i) {
            vec2i p(coord(rng), coord(rng));
            pts.push_back(p);
            tree.add_point(p);
        }

        for (int q = 0; q < 40; ++q) {
            const vec2i pos(coord(rng), coord(rng));
            const int r = rad_dist(rng);
            const long long limit = (Algo == Euclidean) ? 1LL * r * r : static_cast<long long>(r);

            std::vector<unsigned int> exp_range;
            std::vector<unsigned int> exp_range_nearest;
            std::vector<unsigned int> exp_nearest;
            long long best_all = std::numeric_limits<long long>::max();
            long long best_in_range = std::numeric_limits<long long>::max();

            for (unsigned int i = 0; i < pts.size(); ++i) {
                const long long d = calc_vec_distance<Algo, int, long long>(pos, pts[i]);
                if (d < best_all) {
                    best_all = d;
                    exp_nearest = {i};
                } else if (d == best_all) {
                    exp_nearest.push_back(i);
                }
                if (d <= limit) {
                    exp_range.push_back(i);
                    if (d < best_in_range) {
                        best_in_range = d;
                        exp_range_nearest = {i};
                    } else if (d == best_in_range) {
                        exp_range_nearest.push_back(i);
                    }
                }
            }

            EXPECT_EQ(sorted(tree.query_range<Algo>(pos, r)), exp_range);
            EXPECT_EQ(sorted(tree.query_range_nearest<Algo>(pos, r)), exp_range_nearest);
            EXPECT_EQ(sorted(tree.query_nearest<Algo>(pos)), exp_nearest);

            const auto got_rn = tree.get_range_nearest<Algo>(pos, r);
            if (exp_range_nearest.empty()) {
                EXPECT_FALSE(got_rn.has_value());
            } else {
                ASSERT_TRUE(got_rn.has_value());
                EXPECT_NE(std::find(exp_range_nearest.begin(), exp_range_nearest.end(), *got_rn),
                          exp_range_nearest.end());
            }

            const auto got_n = tree.get_nearest<Algo>(pos);
            ASSERT_TRUE(got_n.has_value());
            EXPECT_NE(std::find(exp_nearest.begin(), exp_nearest.end(), *got_n),
                      exp_nearest.end());
        }
    }
}

TEST(KdTreeTest, RandomizedEuclideanAgainstBruteForce) {
    RunRandomizedKdTreeCheck<Euclidean>();
}

TEST(KdTreeTest, RandomizedManhattanAgainstBruteForce) {
    RunRandomizedKdTreeCheck<Manhattan>();
}

TEST(KdTreeTest, FloatingPointCoordinates) {
    kd_tree<double> tree;
    tree.add_point(vec2<double>(0.0, 0.0));   // 0
    tree.add_point(vec2<double>(0.5, 0.5));   // 1: dist = sqrt(0.5) ~= 0.707
    tree.add_point(vec2<double>(2.0, 2.0));   // 2
    tree.add_point(vec2<double>(-1.0, 0.25)); // 3

    const auto nearest = tree.get_nearest<Euclidean>(vec2<double>(0.4, 0.6));
    ASSERT_TRUE(nearest.has_value());
    EXPECT_EQ(*nearest, 1u);

    const auto in_range = sorted(tree.query_range<Euclidean>(vec2<double>(0.0, 0.0), 0.8));
    EXPECT_EQ(in_range, (std::vector<unsigned int>{0, 1}));

    const auto in_manh = sorted(tree.query_range<Manhattan>(vec2<double>(0.0, 0.0), 1.0));
    EXPECT_EQ(in_manh, (std::vector<unsigned int>{0, 1}));
}

} // namespace
