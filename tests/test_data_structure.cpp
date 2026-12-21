#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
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

TEST(ImplicitTreapTest, NonCommutativeMonoidAndLazyShiftWithReverse) {
    // String concatenation (non-commutative) + Caesar shift lazy action + reverse
    constexpr auto op = [](const std::string &a, const std::string &b) { return a + b; };
    constexpr auto e = []() { return std::string{}; };
    constexpr auto mapping = [](int shift, std::string s) {
        shift = ((shift % 26) + 26) % 26;
        for (char &c : s) {
            c = static_cast<char>('a' + (c - 'a' + shift) % 26);
        }
        return s;
    };
    constexpr auto composition = [](int newer, int older) {
        return (newer + older) % 26;
    };
    constexpr auto id = []() { return 0; };

    using Treap = implicit_treap<std::string, op, e, int, mapping, composition, id>;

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
        const int kind = static_cast<int>(rng() % 9);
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
            int l = static_cast<int>(rng() % (n + 1));
            int r = static_cast<int>(rng() % (n + 1));
            if (l > r) std::swap(l, r);
            const int shift = static_cast<int>(rng() % 26);
            tr.apply(l, r, shift);
            for (int i = l; i < r; ++i) {
                ref[i] = static_cast<char>('a' + (ref[i] - 'a' + shift) % 26);
            }
        } else if (kind == 5) {
            const int shift = static_cast<int>(rng() % 26);
            tr.apply_all(shift);
            for (char &c : ref) {
                c = static_cast<char>('a' + (c - 'a' + shift) % 26);
            }
        } else if (kind == 6) {
            const int p = static_cast<int>(rng() % n);
            const char c = static_cast<char>('a' + (rng() % 26));
            tr.set(p, std::string(1, c));
            ref[p] = c;
        } else if (kind == 7) {
            std::array<int, 3> pts{
                static_cast<int>(rng() % (n + 1)),
                static_cast<int>(rng() % (n + 1)),
                static_cast<int>(rng() % (n + 1))
            };
            std::sort(pts.begin(), pts.end());
            tr.rotate(pts[0], pts[1], pts[2]);
            std::rotate(ref.begin() + pts[0], ref.begin() + pts[1], ref.begin() + pts[2]);
        } else {
            const int p = static_cast<int>(rng() % n);
            const int shift = static_cast<int>(rng() % 26);
            tr.apply(p, shift);
            ref[p] = static_cast<char>('a' + (ref[p] - 'a' + shift) % 26);
        }

        const int nn = static_cast<int>(ref.size());
        EXPECT_EQ(tr.all_prod(), ref_prod(0, nn));
        int l = static_cast<int>(rng() % (nn + 1));
        int r = static_cast<int>(rng() % (nn + 1));
        if (l > r) std::swap(l, r);
        EXPECT_EQ(tr.prod(l, r), ref_prod(l, r));
    }
}

TEST(ImplicitTreapTest, DynamicSequenceRangeAffineRangeSum) {
    // Library Checker: Dynamic Sequence Range Affine Range Sum (mod 998244353)
    constexpr long long MOD = 998244353;
    struct S {
        long long sum;
        int len;
    };
    struct F {
        long long b;
        long long c;
    }; // intentionally no operator==

    constexpr auto op = [](S x, S y) -> S {
        return {(x.sum + y.sum) % MOD, x.len + y.len};
    };
    constexpr auto e = []() -> S { return {0, 0}; };
    constexpr auto mapping = [](F f, S x) -> S {
        return {(f.b * x.sum + f.c * x.len) % MOD, x.len};
    };
    constexpr auto composition = [](F newer, F older) -> F {
        return {(newer.b * older.b) % MOD, (newer.b * older.c + newer.c) % MOD};
    };
    constexpr auto id = []() -> F { return {1, 0}; };

    using Treap = implicit_treap<S, op, e, F, mapping, composition, id>;

    std::mt19937_64 rng(998244353);
    std::vector<long long> ref;
    std::vector<S> init;
    for (int i = 0; i < 30; ++i) {
        const long long v = static_cast<long long>(rng() % MOD);
        ref.push_back(v);
        init.push_back({v, 1});
    }
    Treap tr(init);

    for (int q = 0; q < 1000; ++q) {
        const int n = static_cast<int>(ref.size());
        const int type = static_cast<int>(rng() % 7);
        if (type == 0 || n == 0) {
            const int p = static_cast<int>(rng() % (n + 1));
            const long long x = static_cast<long long>(rng() % MOD);
            tr.insert(p, {x, 1});
            ref.insert(ref.begin() + p, x);
        } else if (type == 1 && n > 0) {
            const int p = static_cast<int>(rng() % n);
            const S erased = tr.erase(p);
            EXPECT_EQ(erased.sum, ref[p]);
            EXPECT_EQ(erased.len, 1);
            ref.erase(ref.begin() + p);
        } else if (type == 2) {
            int l = static_cast<int>(rng() % (n + 1));
            int r = static_cast<int>(rng() % (n + 1));
            if (l > r) std::swap(l, r);
            tr.reverse(l, r);
            std::reverse(ref.begin() + l, ref.begin() + r);
        } else if (type == 3) {
            int l = static_cast<int>(rng() % (n + 1));
            int r = static_cast<int>(rng() % (n + 1));
            if (l > r) std::swap(l, r);
            const long long b = static_cast<long long>(rng() % MOD);
            const long long c = static_cast<long long>(rng() % MOD);
            tr.apply(l, r, {b, c});
            for (int i = l; i < r; ++i) {
                ref[i] = (b * ref[i] + c) % MOD;
            }
        } else if (type == 4) {
            int l = static_cast<int>(rng() % (n + 1));
            int r = static_cast<int>(rng() % (n + 1));
            if (l > r) std::swap(l, r);
            long long expected = 0;
            for (int i = l; i < r; ++i) expected = (expected + ref[i]) % MOD;
            const S got = tr.prod(l, r);
            EXPECT_EQ(got.sum, expected);
            EXPECT_EQ(got.len, r - l);
        } else if (type == 5) {
            const int p = static_cast<int>(rng() % n);
            const long long x = static_cast<long long>(rng() % MOD);
            tr.set(p, {x, 1});
            ref[p] = x;
        } else {
            const int p = static_cast<int>(rng() % n);
            EXPECT_EQ(tr.get(p).sum, ref[p]);
        }
    }

    const auto dumped = tr.to_vector();
    ASSERT_EQ(dumped.size(), ref.size());
    for (std::size_t i = 0; i < ref.size(); ++i) {
        EXPECT_EQ(dumped[i].sum, ref[i]);
        EXPECT_EQ(dumped[i].len, 1);
    }
}

TEST(ImplicitTreapTest, RangeAssignZeroAndOverwriteOrder) {
    // Verify has_lazy_tag works properly when assigning 0 (no sentinel collision)
    struct S {
        long long sum;
        int len;
    };
    constexpr auto op = [](S a, S b) -> S { return {a.sum + b.sum, a.len + b.len}; };
    constexpr auto e = []() -> S { return {0, 0}; };
    constexpr auto mapping = [](std::optional<long long> f, S x) -> S {
        return f ? S{*f * x.len, x.len} : x;
    };
    constexpr auto composition = [](std::optional<long long> newer, std::optional<long long> older) {
        return newer ? newer : older;
    };
    constexpr auto id = []() -> std::optional<long long> { return std::nullopt; };

    implicit_treap<S, op, e, std::optional<long long>, mapping, composition, id> tr(
        std::vector<S>{{1, 1}, {2, 1}, {3, 1}, {4, 1}, {5, 1}}
    );
    tr.apply(1, 4, 10LL);
    EXPECT_EQ(tr.all_prod().sum, 1 + 10 + 10 + 10 + 5);
    tr.apply(2, 5, 0LL);
    EXPECT_EQ(tr.all_prod().sum, 1 + 10 + 0 + 0 + 0);
    tr.reverse(0, 3); // 0, 10, 1, 0, 0
    EXPECT_EQ(tr.prod(0, 2).sum, 10);
    EXPECT_EQ(tr.prod(1, 4).sum, 11);
}

static bool pred_sum_le_10(long long s) {
    return s <= 10;
}

TEST(ImplicitTreapTest, BinarySearchMaxRightAndMinLeft) {
    struct S {
        long long sum;
        int len;
    };
    constexpr auto op = [](S a, S b) -> S { return {a.sum + b.sum, a.len + b.len}; };
    constexpr auto e = []() -> S { return {0, 0}; };
    constexpr auto mapping = [](long long f, S x) -> S { return {x.sum + f * x.len, x.len}; };
    constexpr auto composition = [](long long f, long long g) -> long long { return f + g; };
    constexpr auto id = []() -> long long { return 0; };

    // First test template-argument overload max_right<pred> / min_left<pred>
    constexpr auto sum_op = [](long long a, long long b) { return a + b; };
    constexpr auto sum_e = []() { return 0LL; };
    implicit_treap<long long, sum_op, sum_e> simple_tr(std::vector<long long>{3, 4, 5, 2, 1});
    EXPECT_EQ(simple_tr.max_right<pred_sum_le_10>(0), 2); // 3+4=7 <= 10, 3+4+5=12 > 10
    EXPECT_EQ(simple_tr.min_left<pred_sum_le_10>(5), 2);  // 5+2+1=8 <= 10, 4+5+2+1=12 > 10

    // Randomized stress of max_right and min_left with lazy add, reverse, insert, erase
    implicit_treap<S, op, e, long long, mapping, composition, id> tr;
    std::vector<long long> ref;
    std::mt19937 rng(314159);

    for (int i = 0; i < 25; ++i) {
        const long long v = static_cast<long long>(rng() % 10);
        tr.push_back({v, 1});
        ref.push_back(v);
    }

    for (int step = 0; step < 200; ++step) {
        const int n = static_cast<int>(ref.size());
        const int kind = static_cast<int>(rng() % 5);
        if (kind == 0) {
            const int p = static_cast<int>(rng() % (n + 1));
            const long long v = static_cast<long long>(rng() % 10);
            tr.insert(p, {v, 1});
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
        } else if (kind == 3) {
            int l = static_cast<int>(rng() % (n + 1));
            int r = static_cast<int>(rng() % (n + 1));
            if (l > r) std::swap(l, r);
            const long long add = static_cast<long long>(rng() % 5);
            tr.apply(l, r, add);
            for (int i = l; i < r; ++i) ref[i] += add;
        } else {
            const int p = static_cast<int>(rng() % n);
            const long long v = static_cast<long long>(rng() % 10);
            tr.set(p, {v, 1});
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
            EXPECT_EQ(tr.max_right(idx, [&](S x) { return x.sum <= limit; }), exp_r);

            int exp_l = idx;
            long long acc_l = 0;
            while (exp_l > 0 && acc_l + ref[exp_l - 1] <= limit) {
                --exp_l;
                acc_l += ref[exp_l];
            }
            EXPECT_EQ(tr.min_left(idx, [&](S x) { return x.sum <= limit; }), exp_l);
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
    EXPECT_EQ(empty_tr.lower_bound(10), 0);
    EXPECT_EQ(empty_tr.upper_bound(10), 0);
    EXPECT_EQ(empty_tr.lower_bound(0, 0, 10), 0);
    EXPECT_EQ(empty_tr.upper_bound(0, 0, 10), 0);

    // Duplicates & boundary values
    implicit_treap<int> tr(std::vector<int>{10, 20, 20, 20, 30});
    EXPECT_EQ(tr.lower_bound(5), 0);
    EXPECT_EQ(tr.upper_bound(5), 0);
    EXPECT_EQ(tr.lower_bound(10), 0);
    EXPECT_EQ(tr.upper_bound(10), 1);
    EXPECT_EQ(tr.lower_bound(20), 1);
    EXPECT_EQ(tr.upper_bound(20), 4);
    EXPECT_EQ(tr.lower_bound(25), 4);
    EXPECT_EQ(tr.upper_bound(25), 4);
    EXPECT_EQ(tr.lower_bound(30), 4);
    EXPECT_EQ(tr.upper_bound(30), 5);
    EXPECT_EQ(tr.lower_bound(40), 5);
    EXPECT_EQ(tr.upper_bound(40), 5);

    // Full range and empty range overloads
    EXPECT_EQ(tr.lower_bound(0, 5, 20), 1);
    EXPECT_EQ(tr.upper_bound(0, 5, 20), 4);
    EXPECT_EQ(tr.lower_bound(2, 2, 20), 2);
    EXPECT_EQ(tr.upper_bound(2, 2, 20), 2);

    // Sorted subrange inside an overall unsorted sequence
    implicit_treap<int> mixed(std::vector<int>{99, 100, 10, 20, 20, 35, -5, -10});
    EXPECT_EQ(mixed.lower_bound(2, 6, 20), 3);
    EXPECT_EQ(mixed.upper_bound(2, 6, 20), 5);
    EXPECT_EQ(mixed.lower_bound(2, 6, 5), 2);
    EXPECT_EQ(mixed.upper_bound(2, 6, 40), 6);

    // Descending order after reverse with std::greater<>
    tr.reverse(); // 30, 20, 20, 20, 10
    EXPECT_EQ(tr.lower_bound(20, std::greater<>{}), 1);
    EXPECT_EQ(tr.upper_bound(20, std::greater<>{}), 4);
    EXPECT_EQ(tr.lower_bound(35, std::greater<>{}), 0);
    EXPECT_EQ(tr.upper_bound(10, std::greater<>{}), 5);

    // Heterogeneous key lookup on struct elements
    struct Item {
        long long key;
        int id;
    };
    implicit_treap<Item> items(std::vector<Item>{{10, 1}, {20, 2}, {20, 3}, {30, 4}});
    EXPECT_EQ(items.lower_bound(20LL, [](const Item &a, long long k) { return a.key < k; }), 1);
    EXPECT_EQ(items.upper_bound(20LL, [](long long k, const Item &a) { return k < a.key; }), 3);
}

TEST(ImplicitTreapTest, LowerAndUpperBoundWithLazyAddAndReverseStress) {
    // Ordered multiset with uniform lazy shift (+d) and full-sequence reverse (ascending <-> descending)
    struct S {
        long long val;
        int len;
    };
    constexpr auto op = [](S a, S b) -> S { return {a.val + b.val, a.len + b.len}; };
    constexpr auto e = []() -> S { return {0, 0}; };
    constexpr auto mapping = [](long long d, S x) -> S { return {x.val + d * x.len, x.len}; };
    constexpr auto composition = [](long long f, long long g) -> long long { return f + g; };
    constexpr auto id = []() -> long long { return 0; };

    implicit_treap<S, op, e, long long, mapping, composition, id> tr;
    std::vector<long long> ref;
    bool ascending = true;
    std::mt19937 rng(123456);

    auto lb_cmp_asc = [](const S &a, long long k) { return a.val < k; };
    auto ub_cmp_asc = [](long long k, const S &a) { return k < a.val; };
    auto lb_cmp_desc = [](const S &a, long long k) { return a.val > k; };
    auto ub_cmp_desc = [](long long k, const S &a) { return k > a.val; };

    for (int step = 0; step < 600; ++step) {
        const int n = static_cast<int>(ref.size());
        const int kind = static_cast<int>(rng() % 5);
        if (kind <= 1 || n == 0) {
            const long long x = static_cast<long long>(rng() % 40) - 20;
            const int pos = ascending ? tr.lower_bound(x, lb_cmp_asc) : tr.lower_bound(x, lb_cmp_desc);
            const auto it = ascending
                ? std::lower_bound(ref.begin(), ref.end(), x)
                : std::lower_bound(ref.begin(), ref.end(), x, std::greater<>{});
            ASSERT_EQ(pos, static_cast<int>(it - ref.begin()));
            tr.insert(pos, {x, 1});
            ref.insert(it, x);
        } else if (kind == 2) {
            const int p = static_cast<int>(rng() % n);
            tr.erase(p);
            ref.erase(ref.begin() + p);
        } else if (kind == 3) {
            const long long delta = static_cast<long long>(rng() % 11) - 5;
            tr.apply_all(delta);
            for (long long &v : ref) v += delta;
        } else {
            tr.reverse();
            std::reverse(ref.begin(), ref.end());
            ascending = !ascending;
        }

        const int nn = static_cast<int>(ref.size());
        for (int trial = 0; trial < 3; ++trial) {
            const long long q = static_cast<long long>(rng() % 60) - 30;
            int l = static_cast<int>(rng() % (nn + 1));
            int r = static_cast<int>(rng() % (nn + 1));
            if (l > r) std::swap(l, r);

            if (ascending) {
                EXPECT_EQ(tr.lower_bound(q, lb_cmp_asc),
                          static_cast<int>(std::lower_bound(ref.begin(), ref.end(), q) - ref.begin()));
                EXPECT_EQ(tr.upper_bound(q, ub_cmp_asc),
                          static_cast<int>(std::upper_bound(ref.begin(), ref.end(), q) - ref.begin()));
                EXPECT_EQ(tr.lower_bound(l, r, q, lb_cmp_asc),
                          static_cast<int>(std::lower_bound(ref.begin() + l, ref.begin() + r, q) - ref.begin()));
                EXPECT_EQ(tr.upper_bound(l, r, q, ub_cmp_asc),
                          static_cast<int>(std::upper_bound(ref.begin() + l, ref.begin() + r, q) - ref.begin()));
            } else {
                EXPECT_EQ(tr.lower_bound(q, lb_cmp_desc),
                          static_cast<int>(std::lower_bound(ref.begin(), ref.end(), q, std::greater<>{}) - ref.begin()));
                EXPECT_EQ(tr.upper_bound(q, ub_cmp_desc),
                          static_cast<int>(std::upper_bound(ref.begin(), ref.end(), q, std::greater<>{}) - ref.begin()));
                EXPECT_EQ(tr.lower_bound(l, r, q, lb_cmp_desc),
                          static_cast<int>(std::lower_bound(ref.begin() + l, ref.begin() + r, q, std::greater<>{}) - ref.begin()));
                EXPECT_EQ(tr.upper_bound(l, r, q, ub_cmp_desc),
                          static_cast<int>(std::upper_bound(ref.begin() + l, ref.begin() + r, q, std::greater<>{}) - ref.begin()));
            }
        }
    }
}

} // namespace
