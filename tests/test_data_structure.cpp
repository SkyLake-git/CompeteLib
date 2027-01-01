#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <limits>
#include <random>
#include <ranges>
#include <stdexcept>
#include <string>
#include <vector>

#include "data_structure/all"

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

TEST(ImplicitTreapTest, PureSequenceBasicAndLifecycle) {
    implicit_treap<int> empty_tr;
    EXPECT_TRUE(empty_tr.empty());
    EXPECT_EQ(empty_tr.size(), 0);
    EXPECT_TRUE(empty_tr.to_vector().empty());
    empty_tr.reverse();
    empty_tr.reverse(0, 0);
    empty_tr.rotate(0, 0, 0);
    empty_tr.erase_range(0, 0);
    empty_tr.insert_range(0, {});
    EXPECT_TRUE(empty_tr.empty());

    implicit_treap<int> zeros(4);
    EXPECT_EQ(zeros.to_vector(), (std::vector<int>{0, 0, 0, 0}));

    implicit_treap<int> filled(3, 7);
    EXPECT_EQ(filled.to_vector(), (std::vector<int>{7, 7, 7}));

    implicit_treap<int> tr(std::vector<int>{1, 2, 3, 4, 5});
    tr.reserve(32);
    EXPECT_EQ(tr.size(), 5);
    EXPECT_EQ(tr[0], 1);
    EXPECT_EQ(tr.get(4), 5);

    tr.insert(2, 99); // 1, 2, 99, 3, 4, 5
    tr.push_front(0); // 0, 1, 2, 99, 3, 4, 5
    tr.push_back(6);  // 0, 1, 2, 99, 3, 4, 5, 6
    EXPECT_EQ(tr.to_vector(), (std::vector<int>{0, 1, 2, 99, 3, 4, 5, 6}));

    EXPECT_EQ(tr.erase(3), 99);
    EXPECT_EQ(tr.pop_front(), 0);
    EXPECT_EQ(tr.pop_back(), 6);
    EXPECT_EQ(tr.to_vector(), (std::vector<int>{1, 2, 3, 4, 5}));

    tr.set(2, 30);
    EXPECT_EQ(tr.to_vector(), (std::vector<int>{1, 2, 30, 4, 5}));

    tr.reverse(1, 4); // 1, 4, 30, 2, 5
    EXPECT_EQ(tr.to_vector(), (std::vector<int>{1, 4, 30, 2, 5}));

    tr.rotate(1, 3, 5); // [4, 30 | 2, 5] -> [2, 5, 4, 30]
    EXPECT_EQ(tr.to_vector(), (std::vector<int>{1, 2, 5, 4, 30}));

    tr.insert_range(2, {10, 20, 30});
    EXPECT_EQ(tr.to_vector(), (std::vector<int>{1, 2, 10, 20, 30, 5, 4, 30}));

    tr.erase_range(2, 5);
    EXPECT_EQ(tr.to_vector(), (std::vector<int>{1, 2, 5, 4, 30}));

    // Copy and move semantics
    implicit_treap<int> copy_tr(tr);
    copy_tr.set(0, -1);
    EXPECT_EQ(tr[0], 1);
    EXPECT_EQ(copy_tr[0], -1);

    implicit_treap<int> moved_tr(std::move(copy_tr));
    EXPECT_EQ(moved_tr.to_vector(), (std::vector<int>{-1, 2, 5, 4, 30}));

    tr.clear();
    EXPECT_TRUE(tr.empty());
    EXPECT_EQ(tr.size(), 0);
    tr.push_back(42);
    EXPECT_EQ(tr.to_vector(), (std::vector<int>{42}));
}

TEST(ImplicitTreapTest, PureSequenceRandomizedStress) {
    std::mt19937 rng(20261220);
    implicit_treap<int> tr;
    std::vector<int> ref;

    for (int step = 0; step < 800; ++step) {
        const int n = static_cast<int>(ref.size());
        const int op = static_cast<int>(rng() % 11);
        if (op == 0 || (n == 0 && op < 7)) {
            const int p = static_cast<int>(rng() % (n + 1));
            const int v = static_cast<int>(rng() % 1000) - 500;
            tr.insert(p, v);
            ref.insert(ref.begin() + p, v);
        } else if (op == 1) {
            const int v = static_cast<int>(rng() % 1000);
            tr.push_back(v);
            ref.push_back(v);
        } else if (op == 2) {
            const int v = static_cast<int>(rng() % 1000);
            tr.push_front(v);
            ref.insert(ref.begin(), v);
        } else if (op == 3 && n > 0) {
            const int p = static_cast<int>(rng() % n);
            const int got = tr.erase(p);
            EXPECT_EQ(got, ref[p]);
            ref.erase(ref.begin() + p);
        } else if (op == 4 && n > 0) {
            EXPECT_EQ(tr.pop_back(), ref.back());
            ref.pop_back();
        } else if (op == 5 && n > 0) {
            EXPECT_EQ(tr.pop_front(), ref.front());
            ref.erase(ref.begin());
        } else if (op == 6 && n > 0) {
            const int p = static_cast<int>(rng() % n);
            const int v = static_cast<int>(rng() % 1000);
            tr.set(p, v);
            ref[p] = v;
        } else if (op == 7) {
            int l = static_cast<int>(rng() % (n + 1));
            int r = static_cast<int>(rng() % (n + 1));
            if (l > r) std::swap(l, r);
            tr.reverse(l, r);
            std::reverse(ref.begin() + l, ref.begin() + r);
        } else if (op == 8) {
            int a = static_cast<int>(rng() % (n + 1));
            int b = static_cast<int>(rng() % (n + 1));
            int c = static_cast<int>(rng() % (n + 1));
            std::array<int, 3> pts{a, b, c};
            std::sort(pts.begin(), pts.end());
            tr.rotate(pts[0], pts[1], pts[2]);
            std::rotate(ref.begin() + pts[0], ref.begin() + pts[1], ref.begin() + pts[2]);
        } else if (op == 9 && n < 80) {
            const int p = static_cast<int>(rng() % (n + 1));
            const int len = static_cast<int>(rng() % 6);
            std::vector<int> chunk(static_cast<std::size_t>(len));
            for (int &x : chunk) x = static_cast<int>(rng() % 1000);
            tr.insert_range(p, chunk);
            ref.insert(ref.begin() + p, chunk.begin(), chunk.end());
        } else if (op == 10 && n > 0) {
            int l = static_cast<int>(rng() % (n + 1));
            int r = static_cast<int>(rng() % (n + 1));
            if (l > r) std::swap(l, r);
            if (r - l > 10) r = l + 10;
            tr.erase_range(l, r);
            ref.erase(ref.begin() + l, ref.begin() + r);
        }

        ASSERT_EQ(tr.size(), static_cast<int>(ref.size()));
        if (step % 10 == 0) {
            EXPECT_EQ(tr.to_vector(), ref);
        } else if (!ref.empty()) {
            const int p = static_cast<int>(rng() % ref.size());
            EXPECT_EQ(tr[p], ref[p]);
        }
    }
    EXPECT_EQ(tr.to_vector(), ref);
}

struct NonDefaultVal {
    int x;
    explicit NonDefaultVal(int v) : x(v) {}
};

NonDefaultVal ndv_op(NonDefaultVal a, NonDefaultVal b) {
    return NonDefaultVal(a.x + b.x);
}

NonDefaultVal ndv_e() {
    return NonDefaultVal(0);
}

TEST(ImplicitTreapTest, NonDefaultConstructibleMonoid) {
    implicit_treap<NonDefaultVal, ndv_op, ndv_e> tr(3);
    EXPECT_EQ(tr.all_prod().x, 0);
    tr.set(0, NonDefaultVal(10));
    tr.set(1, NonDefaultVal(20));
    tr.insert(1, NonDefaultVal(5));
    EXPECT_EQ(tr.prod(0, 3).x, 35);
    EXPECT_EQ(tr.get(1).x, 5);
}

TEST(ImplicitTreapTest, NonCommutativeMonoidWithReverseStress) {
    // String concatenation (non-commutative) + reverse / rotate / insert / erase / set
    constexpr auto op = [](const std::string &a, const std::string &b) { return a + b; };
    constexpr auto e = []() { return std::string{}; };

    using Treap = implicit_treap<std::string, op, e>;

    std::mt19937 rng(777);
    std::vector<char> ref{'a', 'b', 'c', 'd', 'e', 'f'};
    std::vector<std::string> init;
    for (char c : ref) init.emplace_back(1, c);
    Treap tr(init);

    auto ref_prod = [&](int l, int r) {
        std::string s;
        for (int i = l; i < r; ++i) s.push_back(ref[i]);
        return s;
    };

    for (int step = 0; step < 500; ++step) {
        const int n = static_cast<int>(ref.size());
        const int kind = static_cast<int>(rng() % 6);
        if (kind == 0 || n == 0) {
            const int p = static_cast<int>(rng() % (n + 1));
            const char c = static_cast<char>('a' + (rng() % 26));
            tr.insert(p, std::string(1, c));
            ref.insert(ref.begin() + p, c);
        } else if (kind == 1 && n > 1) {
            const int p = static_cast<int>(rng() % n);
            EXPECT_EQ(tr.erase(p), std::string(1, ref[p]));
            ref.erase(ref.begin() + p);
        } else if (kind == 2) {
            int l = static_cast<int>(rng() % (n + 1));
            int r = static_cast<int>(rng() % (n + 1));
            if (l > r) std::swap(l, r);
            tr.reverse(l, r);
            std::reverse(ref.begin() + l, ref.begin() + r);
        } else if (kind == 3) {
            tr.reverse();
            std::reverse(ref.begin(), ref.end());
        } else if (kind == 4) {
            const int p = static_cast<int>(rng() % n);
            const char c = static_cast<char>('a' + (rng() % 26));
            tr.set(p, std::string(1, c));
            ref[p] = c;
        } else {
            std::array<int, 3> pts{
                static_cast<int>(rng() % (n + 1)),
                static_cast<int>(rng() % (n + 1)),
                static_cast<int>(rng() % (n + 1))
            };
            std::sort(pts.begin(), pts.end());
            tr.rotate(pts[0], pts[1], pts[2]);
            std::rotate(ref.begin() + pts[0], ref.begin() + pts[1], ref.begin() + pts[2]);
        }

        const int nn = static_cast<int>(ref.size());
        EXPECT_EQ(tr.all_prod(), ref_prod(0, nn));
        EXPECT_EQ(tr.front(), std::string(1, ref.front()));
        EXPECT_EQ(tr.back(), std::string(1, ref.back()));
        int l = static_cast<int>(rng() % (nn + 1));
        int r = static_cast<int>(rng() % (nn + 1));
        if (l > r) std::swap(l, r);
        EXPECT_EQ(tr.prod(l, r), ref_prod(l, r));
    }
}

static bool pred_sum_le_10(long long s) {
    return s <= 10;
}

TEST(ImplicitTreapTest, BinarySearchMaxRightAndMinLeft) {
    constexpr auto sum_op = [](long long a, long long b) { return a + b; };
    constexpr auto sum_e = []() { return 0LL; };

    // Template-argument overload max_right<pred> / min_left<pred>
    implicit_treap<long long, sum_op, sum_e> simple_tr(std::vector<long long>{3, 4, 5, 2, 1});
    EXPECT_EQ(simple_tr.max_right<pred_sum_le_10>(0), 2); // 3+4=7 <= 10, 3+4+5=12 > 10
    EXPECT_EQ(simple_tr.min_left<pred_sum_le_10>(5), 2);  // 5+2+1=8 <= 10, 4+5+2+1=12 > 10

    // Randomized stress of max_right and min_left with reverse, insert, erase, set
    implicit_treap<long long, sum_op, sum_e> tr;
    std::vector<long long> ref;
    std::mt19937 rng(314159);

    for (int i = 0; i < 25; ++i) {
        const long long v = static_cast<long long>(rng() % 10);
        tr.push_back(v);
        ref.push_back(v);
    }

    for (int step = 0; step < 200; ++step) {
        const int n = static_cast<int>(ref.size());
        const int kind = static_cast<int>(rng() % 4);
        if (kind == 0) {
            const int p = static_cast<int>(rng() % (n + 1));
            const long long v = static_cast<long long>(rng() % 10);
            tr.insert(p, v);
            ref.insert(ref.begin() + p, v);
        } else if (kind == 1 && n > 5) {
            const int p = static_cast<int>(rng() % n);
            tr.erase(p);
            ref.erase(ref.begin() + p);
        } else if (kind == 2) {
            int l = static_cast<int>(rng() % (n + 1));
            int r = static_cast<int>(rng() % (n + 1));
            if (l > r) std::swap(l, r);
            tr.reverse(l, r);
            std::reverse(ref.begin() + l, ref.begin() + r);
        } else {
            const int p = static_cast<int>(rng() % n);
            const long long v = static_cast<long long>(rng() % 10);
            tr.set(p, v);
            ref[p] = v;
        }

        const int nn = static_cast<int>(ref.size());
        for (int trial = 0; trial < 5; ++trial) {
            const int idx = static_cast<int>(rng() % (nn + 1));
            const long long limit = static_cast<long long>(rng() % 80);

            int exp_r = idx;
            long long acc_r = 0;
            while (exp_r < nn && acc_r + ref[exp_r] <= limit) {
                acc_r += ref[exp_r];
                ++exp_r;
            }
            EXPECT_EQ(tr.max_right(idx, [&](long long x) { return x <= limit; }), exp_r);

            int exp_l = idx;
            long long acc_l = 0;
            while (exp_l > 0 && acc_l + ref[exp_l - 1] <= limit) {
                --exp_l;
                acc_l += ref[exp_l];
            }
            EXPECT_EQ(tr.min_left(idx, [&](long long x) { return x <= limit; }), exp_l);
        }
    }
}

TEST(ImplicitTreapTest, NonCommutativeBinarySearchOrder) {
    constexpr auto op = [](const std::string &a, const std::string &b) { return a + b; };
    constexpr auto e = []() { return std::string{}; };
    implicit_treap<std::string, op, e> tr(std::vector<std::string>{"a", "b", "c", "d", "e"});
    tr.reverse(1, 4); // a, d, c, b, e

    // max_right from 1: "d", "dc", "dcb" (does not contain "cb" until "dcb")
    const int r = tr.max_right(1, [](const std::string &s) {
        return s.find("cb") == std::string::npos;
    });
    EXPECT_EQ(r, 3); // [1, 3) = "dc", [1, 4) = "dcb"

    // min_left from 5: "e", "be", "cbe" (contains "cb" at l=2)
    const int l = tr.min_left(5, [](const std::string &s) {
        return s.find("cb") == std::string::npos;
    });
    EXPECT_EQ(l, 3); // [3, 5) = "be", [2, 5) = "cbe"
}

TEST(ImplicitTreapTest, LinearBuildAndMediumScaleSmoke) {
    constexpr int N = 20000;
    constexpr auto op = [](long long a, long long b) { return a + b; };
    constexpr auto e = []() { return 0LL; };
    std::vector<long long> init(N);
    std::iota(init.begin(), init.end(), 1LL);

    implicit_treap<long long, op, e> tr(init);
    EXPECT_EQ(tr.size(), N);
    EXPECT_EQ(tr.all_prod(), 1LL * N * (N + 1) / 2);

    tr.reverse(0, N);
    EXPECT_EQ(tr[0], N);
    EXPECT_EQ(tr[N - 1], 1);
    EXPECT_EQ(tr.all_prod(), 1LL * N * (N + 1) / 2);

    tr.rotate(0, N / 2, N);
    EXPECT_EQ(tr[0], N / 2);
    EXPECT_EQ(tr.all_prod(), 1LL * N * (N + 1) / 2);
}

TEST(ImplicitTreapTest, LowerBoundAndUpperBoundBasicAndRange) {
    implicit_treap<int> empty_tr;
    EXPECT_EQ(empty_tr.lower_bound(10), empty_tr.end());
    EXPECT_EQ(empty_tr.upper_bound(10), empty_tr.end());
    EXPECT_EQ(empty_tr.lower_bound(0, 0, 10), empty_tr.begin());
    EXPECT_EQ(empty_tr.upper_bound(0, 0, 10), empty_tr.begin());

    // Duplicates & boundary values
    implicit_treap<int> tr(std::vector<int>{10, 20, 20, 20, 30});
    EXPECT_EQ(tr.lower_bound(5) - tr.begin(), 0);
    EXPECT_EQ(tr.upper_bound(5) - tr.begin(), 0);
    EXPECT_EQ(*tr.lower_bound(10), 10);
    EXPECT_EQ(tr.lower_bound(10) - tr.begin(), 0);
    EXPECT_EQ(tr.upper_bound(10) - tr.begin(), 1);
    EXPECT_EQ(*tr.lower_bound(20), 20);
    EXPECT_EQ(tr.lower_bound(20) - tr.begin(), 1);
    EXPECT_EQ(tr.upper_bound(20) - tr.begin(), 4);
    EXPECT_EQ(tr.lower_bound(25) - tr.begin(), 4);
    EXPECT_EQ(tr.upper_bound(25) - tr.begin(), 4);
    EXPECT_EQ(tr.lower_bound(30) - tr.begin(), 4);
    EXPECT_EQ(tr.upper_bound(30), tr.end());
    EXPECT_EQ(tr.lower_bound(40), tr.end());
    EXPECT_EQ(tr.upper_bound(40), tr.end());

    // Full range and empty range overloads
    EXPECT_EQ(tr.lower_bound(0, 5, 20) - tr.begin(), 1);
    EXPECT_EQ(tr.upper_bound(0, 5, 20) - tr.begin(), 4);
    EXPECT_EQ(tr.lower_bound(2, 2, 20) - tr.begin(), 2);
    EXPECT_EQ(tr.upper_bound(2, 2, 20) - tr.begin(), 2);

    // Sorted subrange inside an overall unsorted sequence
    implicit_treap<int> mixed(std::vector<int>{99, 100, 10, 20, 20, 35, -5, -10});
    EXPECT_EQ(mixed.lower_bound(2, 6, 20) - mixed.begin(), 3);
    EXPECT_EQ(mixed.upper_bound(2, 6, 20) - mixed.begin(), 5);
    EXPECT_EQ(mixed.lower_bound(2, 6, 5) - mixed.begin(), 2);
    EXPECT_EQ(mixed.upper_bound(2, 6, 40) - mixed.begin(), 6);

    // Descending order after reverse with std::greater<>
    tr.reverse(); // 30, 20, 20, 20, 10
    EXPECT_EQ(tr.lower_bound(20, std::greater<>{}) - tr.begin(), 1);
    EXPECT_EQ(tr.upper_bound(20, std::greater<>{}) - tr.begin(), 4);
    EXPECT_EQ(tr.lower_bound(35, std::greater<>{}) - tr.begin(), 0);
    EXPECT_EQ(tr.upper_bound(10, std::greater<>{}), tr.end());

    // Heterogeneous key lookup on struct elements
    struct Item {
        long long key;
        int id;
    };
    implicit_treap<Item> items(std::vector<Item>{{10, 1}, {20, 2}, {20, 3}, {30, 4}});
    EXPECT_EQ(items.lower_bound(20LL, [](const Item &a, long long k) { return a.key < k; }) - items.begin(), 1);
    EXPECT_EQ(items.upper_bound(20LL, [](long long k, const Item &a) { return k < a.key; }) - items.begin(), 3);
    EXPECT_EQ(items.lower_bound(20LL, [](const Item &a, long long k) { return a.key < k; })->id, 2);
}

TEST(SortedImplicitTreapTest, BasicOperationsAndStability) {
    sorted_implicit_treap<int> empty_st;
    EXPECT_TRUE(empty_st.empty());
    EXPECT_EQ(empty_st.size(), 0);
    EXPECT_FALSE(empty_st.contains(10));
    EXPECT_EQ(empty_st.count(10), 0);
    EXPECT_FALSE(empty_st.erase_one(10));
    EXPECT_EQ(empty_st.erase_all(10), 0);
    EXPECT_EQ(empty_st.lower_bound(10), empty_st.end());
    EXPECT_EQ(empty_st.upper_bound(10), empty_st.end());

    // Unsorted vector input is automatically sorted
    sorted_implicit_treap<int> st(std::vector<int>{30, 10, 20, 10, 40});
    EXPECT_EQ(st.to_vector(), (std::vector<int>{10, 10, 20, 30, 40}));
    EXPECT_EQ(st.front(), 10);
    EXPECT_EQ(st.back(), 40);
    EXPECT_TRUE(st.contains(20));
    EXPECT_FALSE(st.contains(25));
    EXPECT_EQ(st.count(10), 2);
    EXPECT_EQ(st.lower_bound(10), st.begin());
    EXPECT_EQ(st.upper_bound(10) - st.begin(), 2);
    EXPECT_EQ(st.lower_bound(1, 4, 20) - st.begin(), 2);
    EXPECT_EQ(st.upper_bound(1, 4, 20) - st.begin(), 3);

    // insert / insert_unique / insert_range
    EXPECT_EQ(st.insert(20), 3);
    EXPECT_EQ(st.to_vector(), (std::vector<int>{10, 10, 20, 20, 30, 40}));
    EXPECT_FALSE(st.insert_unique(20));
    EXPECT_TRUE(st.insert_unique(25));
    EXPECT_EQ(st.to_vector(), (std::vector<int>{10, 10, 20, 20, 25, 30, 40}));

    st.insert_range({5, 20, 50});
    EXPECT_EQ(st.to_vector(), (std::vector<int>{5, 10, 10, 20, 20, 20, 25, 30, 40, 50}));

    // erase_one / erase_all / erase_at / pop_front / pop_back / erase_range
    EXPECT_TRUE(st.erase_one(10));
    EXPECT_EQ(st.count(10), 1);
    EXPECT_EQ(st.erase_all(20), 3);
    EXPECT_FALSE(st.contains(20));
    EXPECT_EQ(st.erase_all(999), 0);
    EXPECT_EQ(st.pop_front(), 5);
    EXPECT_EQ(st.pop_back(), 50);
    EXPECT_EQ(st.to_vector(), (std::vector<int>{10, 25, 30, 40}));
    EXPECT_EQ(st.erase_at(1), 25);
    st.erase_range(1, 3);
    EXPECT_EQ(st.to_vector(), (std::vector<int>{10}));

    // replace_at
    sorted_implicit_treap<int> rep(std::vector<int>{10, 20, 30, 40});
    EXPECT_EQ(rep.replace_at(1, 5), 0);   // 20 -> 5 (move to front)
    EXPECT_EQ(rep.to_vector(), (std::vector<int>{5, 10, 30, 40}));
    EXPECT_EQ(rep.replace_at(1, 50), 3);  // 10 -> 50 (move to back)
    EXPECT_EQ(rep.to_vector(), (std::vector<int>{5, 30, 40, 50}));
    EXPECT_EQ(rep.replace_at(2, 35), 2);  // 40 -> 35 (stay in place)
    EXPECT_EQ(rep.to_vector(), (std::vector<int>{5, 30, 35, 50}));
    EXPECT_EQ(rep.replace_at(1, 35), 2);  // 30 -> 35 (equal key placed after existing)
    EXPECT_EQ(rep.to_vector(), (std::vector<int>{5, 35, 35, 50}));

    // get_mut_unchecked (non-monoid returns S&, preserving sort order)
    rep.get_mut_unchecked(2) = 40;
    EXPECT_EQ(rep.to_vector(), (std::vector<int>{5, 35, 40, 50}));
    rep.get_mut_unchecked(3) += 10;
    EXPECT_EQ(rep.get(3), 60);

    // Stability for equal keys
    struct Entry {
        int key;
        int order;
    };
    struct EntryCmp {
        bool operator()(const Entry &a, const Entry &b) const { return a.key < b.key; }
        bool operator()(const Entry &a, int k) const { return a.key < k; }
        bool operator()(int k, const Entry &a) const { return k < a.key; }
    };
    sorted_implicit_treap<Entry, EntryCmp> entries(
        std::vector<Entry>{{2, 1}, {1, 1}, {2, 2}, {1, 2}}
    );
    entries.insert({2, 3});
    EXPECT_TRUE(entries.contains(2));
    EXPECT_EQ(entries.count(2), 3);
    const auto vec = entries.to_vector();
    ASSERT_EQ(vec.size(), 5u);
    EXPECT_EQ(vec[0].key, 1); EXPECT_EQ(vec[0].order, 1);
    EXPECT_EQ(vec[1].key, 1); EXPECT_EQ(vec[1].order, 2);
    EXPECT_EQ(vec[2].key, 2); EXPECT_EQ(vec[2].order, 1);
    EXPECT_EQ(vec[3].key, 2); EXPECT_EQ(vec[3].order, 2);
    EXPECT_EQ(vec[4].key, 2); EXPECT_EQ(vec[4].order, 3);
    EXPECT_TRUE(entries.erase_one(2));
    EXPECT_EQ(entries.count(2), 2);
}

TEST(SortedImplicitTreapTest, CustomComparatorAndMonoidAggregation) {
    constexpr auto sum_op = [](long long a, long long b) { return a + b; };
    constexpr auto sum_e = []() { return 0LL; };

    // Descending order with range sum
    sorted_implicit_treap<long long, std::greater<>, sum_op, sum_e> desc(
        std::vector<long long>{5, 1, 9, 3, 7}
    );
    EXPECT_EQ(desc.to_vector(), (std::vector<long long>{9, 7, 5, 3, 1}));
    // Sum of top 3 elements
    EXPECT_EQ(desc.prod(0, 3), 21);
    EXPECT_EQ(desc.all_prod(), 25);
    EXPECT_EQ(desc.max_right<pred_sum_le_10>(0), 1); // 9 <= 10, 9+7=16 > 10
    EXPECT_EQ(desc.min_left<pred_sum_le_10>(5), 2);  // 5+3+1=9 <= 10, 7+5+3+1=16 > 10
    EXPECT_EQ(desc.replace_at(4, 10), 0);            // 1 -> 10 in descending order
    EXPECT_EQ(desc.to_vector(), (std::vector<long long>{10, 9, 7, 5, 3}));
    EXPECT_EQ(desc.all_prod(), 34);
    EXPECT_EQ(desc.prod(0, 3), 26);

    // get_mut_unchecked (monoid returns reference_proxy, updating aggregates)
    desc.get_mut_unchecked(0) = 12;
    EXPECT_EQ(desc.all_prod(), 36);
    EXPECT_EQ(desc.prod(0, 2), 21);
    desc.get_mut_unchecked(4) += 1;
    EXPECT_EQ(desc.all_prod(), 37);
    EXPECT_EQ(desc.get(4), 4);

    // Ascending order with value-range sum via lower_bound / upper_bound
    sorted_implicit_treap<long long, std::less<>, sum_op, sum_e> asc(
        std::vector<long long>{10, 2, 8, 4, 6, 4}
    );
    const int l = static_cast<int>(asc.lower_bound(4) - asc.begin());
    const int r = static_cast<int>(asc.upper_bound(8) - asc.begin());
    EXPECT_EQ(asc.prod(l, r), 4 + 4 + 6 + 8);
}

TEST(SortedImplicitTreapTest, RandomizedStressAgainstSortedVector) {
    constexpr auto sum_op = [](long long a, long long b) { return a + b; };
    constexpr auto sum_e = []() { return 0LL; };

    sorted_implicit_treap<long long, std::less<>, sum_op, sum_e> st;
    std::vector<long long> ref;
    std::mt19937 rng(20261221);

    for (int step = 0; step < 800; ++step) {
        const int n = static_cast<int>(ref.size());
        const int kind = static_cast<int>(rng() % 10);
        if (kind <= 1 || n == 0) {
            const long long x = static_cast<long long>(rng() % 30);
            const auto it = std::upper_bound(ref.begin(), ref.end(), x);
            const int expected_pos = static_cast<int>(it - ref.begin());
            EXPECT_EQ(st.insert(x), expected_pos);
            ref.insert(it, x);
        } else if (kind == 2) {
            const long long x = static_cast<long long>(rng() % 30);
            const auto it = std::lower_bound(ref.begin(), ref.end(), x);
            const bool exists = (it != ref.end() && *it == x);
            EXPECT_EQ(st.insert_unique(x), !exists);
            if (!exists) ref.insert(it, x);
        } else if (kind == 3) {
            const long long x = static_cast<long long>(rng() % 30);
            const auto it = std::lower_bound(ref.begin(), ref.end(), x);
            const bool exists = (it != ref.end() && *it == x);
            EXPECT_EQ(st.erase_one(x), exists);
            if (exists) ref.erase(it);
        } else if (kind == 4) {
            const long long x = static_cast<long long>(rng() % 30);
            const auto [first, last] = std::equal_range(ref.begin(), ref.end(), x);
            const int expected_cnt = static_cast<int>(last - first);
            EXPECT_EQ(st.erase_all(x), expected_cnt);
            ref.erase(first, last);
        } else if (kind == 5) {
            const int p = static_cast<int>(rng() % n);
            EXPECT_EQ(st.erase_at(p), ref[p]);
            ref.erase(ref.begin() + p);
        } else if (kind == 6) {
            EXPECT_EQ(st.pop_front(), ref.front());
            ref.erase(ref.begin());
        } else if (kind == 7) {
            EXPECT_EQ(st.pop_back(), ref.back());
            ref.pop_back();
        } else if (kind == 8) {
            const int p = static_cast<int>(rng() % n);
            const long long x = static_cast<long long>(rng() % 30);
            ref.erase(ref.begin() + p);
            const auto it = std::upper_bound(ref.begin(), ref.end(), x);
            const int expected_pos = static_cast<int>(it - ref.begin());
            EXPECT_EQ(st.replace_at(p, x), expected_pos);
            ref.insert(it, x);
        } else if (n < 60) {
            const int len = static_cast<int>(rng() % 5);
            std::vector<long long> chunk(static_cast<std::size_t>(len));
            for (long long &v : chunk) v = static_cast<long long>(rng() % 30);
            st.insert_range(chunk);
            ref.insert(ref.end(), chunk.begin(), chunk.end());
            std::sort(ref.begin(), ref.end());
        }

        ASSERT_EQ(st.size(), static_cast<int>(ref.size()));
        const int nn = static_cast<int>(ref.size());
        const long long q = static_cast<long long>(rng() % 35) - 2;
        const auto lb = std::lower_bound(ref.begin(), ref.end(), q);
        const auto ub = std::upper_bound(ref.begin(), ref.end(), q);
        EXPECT_EQ(st.lower_bound(q) - st.begin(), lb - ref.begin());
        EXPECT_EQ(st.upper_bound(q) - st.begin(), ub - ref.begin());
        EXPECT_EQ(st.count(q), static_cast<int>(ub - lb));
        EXPECT_EQ(st.contains(q), lb != ub);

        int l = static_cast<int>(rng() % (nn + 1));
        int r = static_cast<int>(rng() % (nn + 1));
        if (l > r) std::swap(l, r);
        long long exp_sum = 0;
        for (int i = l; i < r; ++i) exp_sum += ref[i];
        EXPECT_EQ(st.prod(l, r), exp_sum);

        if (step % 20 == 0) {
            EXPECT_EQ(st.to_vector(), ref);
            const long long limit = static_cast<long long>(rng() % 100);
            int exp_r = l;
            long long acc = 0;
            while (exp_r < nn && acc + ref[exp_r] <= limit) {
                acc += ref[exp_r];
                ++exp_r;
            }
            EXPECT_EQ(st.max_right(l, [&](long long x) { return x <= limit; }), exp_r);
        }
    }
    EXPECT_EQ(st.to_vector(), ref);
}

TEST(ImplicitTreapTest, IteratorsBeginEnd) {
    static_assert(std::random_access_iterator<implicit_treap<int>::const_iterator>);
    static_assert(std::random_access_iterator<implicit_treap<int>::iterator>);
    static_assert(std::ranges::random_access_range<implicit_treap<int>>);
    static_assert(std::ranges::random_access_range<const implicit_treap<int>>);

    implicit_treap<int> empty_tr;
    EXPECT_EQ(empty_tr.begin(), empty_tr.end());
    EXPECT_EQ(empty_tr.cbegin(), empty_tr.cend());
    EXPECT_EQ(empty_tr.end() - empty_tr.begin(), 0);
    int empty_cnt = 0;
    for (int x : empty_tr) {
        (void)x;
        ++empty_cnt;
    }
    EXPECT_EQ(empty_cnt, 0);

    implicit_treap<int> tr(std::vector<int>{10, 20, 30, 40, 50});
    std::vector<int> collected;
    for (int x : tr) collected.push_back(x);
    EXPECT_EQ(collected, (std::vector<int>{10, 20, 30, 40, 50}));

    // Const range-for and reverse interaction
    tr.reverse(1, 4); // 10, 40, 30, 20, 50
    const auto &ctr = tr;
    EXPECT_EQ((std::vector<int>(ctr.begin(), ctr.end())), (std::vector<int>{10, 40, 30, 20, 50}));

    // Random-access arithmetic, arrow, subscript, comparisons
    auto it = tr.begin();
    EXPECT_EQ(*it, 10);
    EXPECT_EQ(it[2], 30);
    EXPECT_EQ(*(it + 3), 20);
    EXPECT_EQ(*(2 + it), 30);
    it += 4;
    EXPECT_EQ(*it, 50);
    EXPECT_EQ(it - tr.begin(), 4);
    EXPECT_EQ(tr.end() - it, 1);
    EXPECT_EQ(*(--it), 20);
    EXPECT_EQ(*(it--), 20);
    EXPECT_EQ(*it, 30);
    EXPECT_EQ(*(it++), 30);
    EXPECT_EQ(*it, 20);
    EXPECT_LT(tr.begin(), it);
    EXPECT_LE(tr.begin(), tr.begin());
    EXPECT_GT(tr.end(), it);

    // operator->
    implicit_treap<std::string> str_tr(std::vector<std::string>{"ab", "cdef"});
    EXPECT_EQ(str_tr.begin()->size(), 2u);
    EXPECT_EQ((str_tr.begin() + 1)->size(), 4u);

    // Default-constructed iterator equality
    implicit_treap<int>::const_iterator def1, def2;
    EXPECT_EQ(def1, def2);
    EXPECT_NE(def1, tr.begin());
    EXPECT_EQ(def1 - def2, 0);
}

TEST(SortedImplicitTreapTest, IteratorsBeginEnd) {
    static_assert(std::random_access_iterator<sorted_implicit_treap<int>::const_iterator>);
    static_assert(std::ranges::random_access_range<sorted_implicit_treap<int>>);
    static_assert(std::ranges::random_access_range<const sorted_implicit_treap<int>>);

    sorted_implicit_treap<int> empty_st;
    EXPECT_EQ(empty_st.begin(), empty_st.end());
    EXPECT_EQ(empty_st.cbegin(), empty_st.cend());

    sorted_implicit_treap<int> st(std::vector<int>{30, 10, 20, 10, 40});
    const std::vector<int> via_iter(st.begin(), st.end());
    EXPECT_EQ(via_iter, (std::vector<int>{10, 10, 20, 30, 40}));

    auto lb = std::lower_bound(st.begin(), st.end(), 20);
    ASSERT_NE(lb, st.end());
    EXPECT_EQ(*lb, 20);
    EXPECT_EQ(lb - st.begin(), 2);

    const auto &cst = st;
    std::vector<int> via_range;
    for (int x : cst) via_range.push_back(x);
    EXPECT_EQ(via_range, (std::vector<int>{10, 10, 20, 30, 40}));
}

TEST(ImplicitTreapTest, WritableAccessAndIteratorsNoMonoid) {
    static_assert(std::indirectly_writable<implicit_treap<int>::iterator, int>);
    static_assert(std::sortable<implicit_treap<int>::iterator>);
    static_assert(std::convertible_to<implicit_treap<int>::iterator, implicit_treap<int>::const_iterator>);
    static_assert(std::same_as<implicit_treap<int>::reference, int &>);

    implicit_treap<int> tr(std::vector<int>{5, 2, 4, 1, 3});
    tr[0] = 50;
    tr[1] += 10;
    ++tr[2];
    EXPECT_EQ(tr[2]++, 5);
    tr.front() = 99;
    tr.back() = 7;
    EXPECT_EQ(tr.to_vector(), (std::vector<int>{99, 12, 6, 1, 7}));

    // Iterator writes, update(), and reverse interaction
    auto it = tr.begin();
    *it = 10;
    it[1] = 20;
    *(it + 2) = 30;
    tr.set(3, 40);
    tr.update(4, [](int &x) { x *= 10; });
    EXPECT_EQ(tr.to_vector(), (std::vector<int>{10, 20, 30, 40, 70}));

    tr.reverse(1, 4); // 10, 40, 30, 20, 70
    tr[1] = 45;
    *(tr.begin() + 3) = 15;
    EXPECT_EQ(tr.to_vector(), (std::vector<int>{10, 45, 30, 15, 70}));

    std::sort(tr.begin(), tr.end());
    EXPECT_EQ(tr.to_vector(), (std::vector<int>{10, 15, 30, 45, 70}));
    *tr.lower_bound(30) = 35;
    EXPECT_EQ(tr.to_vector(), (std::vector<int>{10, 15, 35, 45, 70}));

    // Mixed iterator / const_iterator comparisons
    EXPECT_EQ(tr.begin(), tr.cbegin());
    EXPECT_NE(tr.begin(), tr.cend());
    EXPECT_EQ(tr.cend() - tr.begin(), 5);

    // Struct member write via operator[] and iterator->
    struct NodeVal {
        int a;
        int b;
    };
    implicit_treap<NodeVal> pts(std::vector<NodeVal>{{1, 2}, {3, 4}});
    pts[0].a = 10;
    (pts.begin() + 1)->b = 40;
    EXPECT_EQ(pts[0].a, 10);
    EXPECT_EQ(pts[1].b, 40);
}

TEST(ImplicitTreapTest, WritableAccessAndProxiesWithMonoid) {
    constexpr auto sum_op = [](long long a, long long b) { return a + b; };
    constexpr auto sum_e = []() { return 0LL; };
    using SumTreap = implicit_treap<long long, sum_op, sum_e>;

    static_assert(std::random_access_iterator<SumTreap::iterator>);
    static_assert(std::random_access_iterator<SumTreap::const_iterator>);
    static_assert(std::ranges::random_access_range<SumTreap>);
    static_assert(std::ranges::random_access_range<const SumTreap>);
    static_assert(std::indirectly_writable<SumTreap::iterator, long long>);
    static_assert(std::sortable<SumTreap::iterator>);
    static_assert(std::convertible_to<SumTreap::iterator, SumTreap::const_iterator>);

    SumTreap tr(std::vector<long long>{10, 20, 30, 40, 50});
    tr[0] = 1;
    tr.back() = 5;
    tr[1] = tr[3]; // 40
    EXPECT_EQ(tr.to_vector(), (std::vector<long long>{1, 40, 30, 40, 5}));
    EXPECT_EQ(tr.all_prod(), 116);
    EXPECT_EQ(tr.prod(1, 4), 110);

    tr[0] += 9;      // 10
    tr[1] -= tr[0];  // 30
    tr[1] += tr[1];  // 60
    tr[2] *= 2;      // 60
    tr[3] /= 4;      // 10
    tr[4] %= 3;      // 2
    EXPECT_EQ(tr.all_prod(), 142);

    ++tr[0];
    EXPECT_EQ(tr[0]++, 11);
    --tr[0];
    EXPECT_EQ(tr[0]--, 11);
    EXPECT_EQ(tr[0], 10);

    // Iterator writes, swap, std::ranges algorithms, and update()
    auto it = tr.begin();
    *it = 50;
    it[1] = 10;
    it[2] = 40;
    it[3] = 20;
    it[4] = 30;
    std::ranges::sort(tr);
    EXPECT_EQ(tr.to_vector(), (std::vector<long long>{10, 20, 30, 40, 50}));
    EXPECT_EQ(tr.all_prod(), 150);
    EXPECT_EQ(tr.prod(1, 4), 90);

    std::ranges::reverse(tr);
    EXPECT_EQ(tr.to_vector(), (std::vector<long long>{50, 40, 30, 20, 10}));
    EXPECT_EQ(tr.all_prod(), 150);

    std::ranges::fill(tr.begin() + 1, tr.begin() + 4, 7LL);
    EXPECT_EQ(tr.to_vector(), (std::vector<long long>{50, 7, 7, 7, 10}));
    EXPECT_EQ(tr.all_prod(), 81);

    tr.update(2, [](long long &x) { x += 100; });
    EXPECT_EQ(tr[2], 107);
    EXPECT_EQ(tr.all_prod(), 181);
}

TEST(ImplicitTreapTest, WritableArrowProxyWithNonCommutativeMonoid) {
    constexpr auto str_op = [](const std::string &a, const std::string &b) { return a + b; };
    constexpr auto str_e = []() { return std::string{}; };
    using StrTreap = implicit_treap<std::string, str_op, str_e>;

    StrTreap tr(std::vector<std::string>{"a", "b", "c", "d", "e"});
    tr.reverse(1, 4); // a, d, c, b, e
    EXPECT_EQ(tr.all_prod(), "adcbe");

    (tr.begin() + 1)->push_back('!'); // d!
    EXPECT_EQ(tr.all_prod(), "ad!cbe");
    EXPECT_EQ(tr.prod(1, 4), "d!cb");

    tr[2] += "X"; // cX
    EXPECT_EQ(tr.all_prod(), "ad!cXbe");

    // Reverse again to verify rev_acc was updated by arrow_proxy and reference_proxy
    tr.reverse();
    EXPECT_EQ(tr.all_prod(), "ebcXd!a");
    EXPECT_EQ(tr.prod(1, 4), "bcXd!");

    // Non-default-constructible struct with arrow_proxy and operator[]=
    implicit_treap<NonDefaultVal, ndv_op, ndv_e> ndv(3);
    ndv[0] = NonDefaultVal(10);
    (ndv.begin() + 1)->x = 25;
    ndv.update(2, [](NonDefaultVal &v) { v.x = 5; });
    EXPECT_EQ(ndv.all_prod().x, 40);
    EXPECT_EQ(ndv.prod(0, 2).x, 35);
}

} // namespace
