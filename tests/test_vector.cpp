#include <gtest/gtest.h>

#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "vector.hpp"

namespace {
    TEST(VectorTest, Vec2ConstructorsAndArithmetic) {
        vec2i def;
        EXPECT_EQ(def.x, 0);
        EXPECT_EQ(def.y, 0);

        vec2i a(3, 4);
        EXPECT_EQ(a.x, 3);
        EXPECT_EQ(a.y, 4);

        std::pair<int, int> p{7, -2};
        vec2i from_pair(p);
        EXPECT_EQ(from_pair.x, 7);
        EXPECT_EQ(from_pair.y, -2);

        vec2i b(1, 2);
        EXPECT_EQ(a + b, vec2i(4, 6));
        EXPECT_EQ(a - b, vec2i(2, 2));
        EXPECT_EQ(a * b, vec2i(3, 8));
        EXPECT_EQ(vec2i(9, 8) / vec2i(3, 2), vec2i(3, 4));
        EXPECT_NE(a, b);

        vec2i c = a;
        c += b;
        EXPECT_EQ(c, vec2i(4, 6));
        c -= b;
        EXPECT_EQ(c, vec2i(3, 4));
        c *= vec2i(2, 3);
        EXPECT_EQ(c, vec2i(6, 12));
        c /= vec2i(3, 4);
        EXPECT_EQ(c, vec2i(2, 3));

        std::ostringstream oss;
        oss << a;
        EXPECT_EQ(oss.str(), "x: 3 y: 4");
    }

    TEST(VectorTest, Vec2LengthAndDistance) {
        vec2i a(3, 4);
        vec2i b(6, 8);
        EXPECT_NEAR(static_cast<double>(a.length()), 5.0, 1e-12);
        EXPECT_NEAR(static_cast<double>(a.distance(b)), 5.0, 1e-12);

        vec2<double> d1(1.5, -2.5);
        vec2<double> d2(-1.5, 1.5);
        EXPECT_NEAR(static_cast<double>(d1.distance(d2)), 5.0, 1e-12);
    }

    TEST(VectorTest, CalcAndEvalVecDistance) {
        const vec2i a(1, 2);
        const vec2i b(4, 6);

        // Euclidean returns squared distance
        EXPECT_EQ((calc_vec_distance<Euclidean, int, long long>(a, b)), 25LL);
        EXPECT_EQ((calc_vec_distance<Manhattan, int, long long>(a, b)), 7LL);

        // Symmetry and negative coordinates
        const vec2i c(-3, -4);
        EXPECT_EQ((calc_vec_distance<Euclidean, int, long long>(a, c)), 52LL);
        EXPECT_EQ((calc_vec_distance<Manhattan, int, long long>(a, c)), 10LL);

        // eval_vec_distance checks exact boundary (inclusive)
        EXPECT_TRUE((eval_vec_distance<Euclidean, int, long long>(a, b, 5LL)));
        EXPECT_FALSE((eval_vec_distance<Euclidean, int, long long>(a, b, 4LL)));
        EXPECT_TRUE((eval_vec_distance<Manhattan, int, long long>(a, b, 7LL)));
        EXPECT_FALSE((eval_vec_distance<Manhattan, int, long long>(a, b, 6LL)));
    }

    TEST(VectorTest, Vec2iHasher) {
        vec2i_hasher hasher(4, 5);
        std::unordered_set<long long> codes;
        for (int x = 0; x < 4; ++x) {
            for (int y = 0; y < 5; ++y) {
                const vec2i v(x, y);
                const long long code = hasher.encode(v);
                EXPECT_EQ(code, hasher.encode_from(x, y));
                EXPECT_EQ(hasher.decode(code), v);
                EXPECT_EQ(hasher(v), static_cast<std::size_t>(code));
                codes.insert(code);
            }
        }
        EXPECT_EQ(codes.size(), 20u);

        // Change dimensions
        hasher.change(3, 2);
        EXPECT_EQ(hasher.encode(vec2i(2, 1)), 5LL);
        EXPECT_EQ(hasher.decode(5LL), vec2i(2, 1));

        // Works as custom hasher for std::unordered_map
        std::unordered_map<vec2i, int, vec2i_hasher> mp(16, vec2i_hasher(3, 2));
        mp[vec2i(1, 1)] = 99;
        EXPECT_EQ(mp[vec2i(1, 1)], 99);
    }

    TEST(VectorTest, ImmutableVec2iHasher) {
        immutable_vec2i_hasher < 5, 7 > hasher;
        for (int x = 0; x < 5; ++x) {
            for (int y = 0; y < 7; ++y) {
                const vec2i v(x, y);
                const long long code = hasher.encode(v);
                EXPECT_EQ(code, hasher.encode_from(x, y));
                EXPECT_EQ(hasher.decode(code), v);
                EXPECT_EQ(hasher(v), static_cast<std::size_t>(code));
            }
        }

        std::unordered_map<vec2i, std::string, immutable_vec2i_hasher<5, 7>> mp;
        mp[vec2i(4, 6)] = "corner";
        EXPECT_EQ(mp[vec2i(4, 6)], "corner");
    }

    TEST(VectorTest, DirectionConstants) {
        EXPECT_EQ(dv[0], vec2i(0, 1));
        EXPECT_EQ(dv[1], vec2i(1, 0));
        EXPECT_EQ(dv[2], vec2i(0, -1));
        EXPECT_EQ(dv[3], vec2i(-1, 0));

        EXPECT_EQ(dvw[0].first, vec2i(0, 1));
        EXPECT_EQ(dvw[0].second, 'D');
        EXPECT_EQ(dvw[1].first, vec2i(1, 0));
        EXPECT_EQ(dvw[1].second, 'R');
        EXPECT_EQ(dvw[2].first, vec2i(0, -1));
        EXPECT_EQ(dvw[2].second, 'U');
        EXPECT_EQ(dvw[3].first, vec2i(-1, 0));
        EXPECT_EQ(dvw[3].second, 'L');
    }
} // namespace
