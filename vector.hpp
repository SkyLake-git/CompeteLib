#pragma once
#include <cassert>
#include <cmath>
#include <ostream>
#include <stdexcept>
#include <unordered_map>
#include <vector>

#include "./typings.hpp"
#include "./utils.hpp"

template<Arithmetic T>
struct vec2 {
    T x{};
    T y{};

    vec2() = default;

    vec2(T p_x, T p_y) : x(p_x), y(p_y) {
    }

    explicit vec2(std::pair<T, T> &a) {
        this->x = a.first;
        this->y = a.second;
    }

    long double distance(vec2 &another) {
        return std::hypotl(static_cast<long double>(this->x - another.x),
                           static_cast<long double>(this->y - another.y));
    }

    T distance_squared(vec2 &another) {
        return (this->x - another.x) * (this->x - another.x) + (this->y - another.y) * (this->y - another.y);
    }

    long double length() {
        return std::hypotl(static_cast<long double>(this->x), static_cast<long double>(this->y));
    }

    vec2 operator+(const vec2 &another) const {
        return vec2{this->x + another.x, this->y + another.y};
    }

    vec2 operator-(const vec2 &another) const {
        return vec2{this->x - another.x, this->y - another.y};
    }

    vec2 operator*(const vec2 &another) const {
        return vec2{this->x * another.x, this->y * another.y};
    }

    vec2 operator/(const vec2 &another) const {
        return vec2{this->x / another.x, this->y / another.y};
    }

    vec2 &operator+=(const vec2 &another) {
        this->x += another.x;
        this->y += another.y;
        return *this;
    }

    vec2 &operator-=(const vec2 &another) {
        this->x -= another.x;
        this->y -= another.y;
        return *this;
    }

    vec2 &operator*=(const vec2 &another) {
        this->x *= another.x;
        this->y *= another.y;
        return *this;
    }

    vec2 &operator/=(const vec2 &another) {
        this->x /= another.x;
        this->y /= another.y;
        return *this;
    }

    bool operator==(const vec2 &another) const {
        return this->x == another.x && this->y == another.y;
    }

    bool operator!=(const vec2 &another) const {
        return !(*this == another);
    }

    friend std::ostream &operator<<(std::ostream &os, const vec2 &obj) {
        return os << "x: " << obj.x << " y: " << obj.y;
    }
};

using vec2i = vec2<int>;
using vec2l = vec2<long long>;
using vec2d = vec2<double>;
using vec2i128 = vec2<__int128_t>;

template<DistanceAlgo C, Arithmetic T, Arithmetic R>
R calc_vec_distance(const vec2<T> &a, const vec2<T> &b) {
    const R dx = static_cast<R>(a.x) - static_cast<R>(b.x);
    const R dy = static_cast<R>(a.y) - static_cast<R>(b.y);
    if constexpr (C == Euclidean) {
        return dx * dx + dy * dy;
    } else if constexpr (C == Manhattan) {
        return (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
    } else {
        throw std::logic_error("");
    }
}

template<DistanceAlgo C, Arithmetic T, Arithmetic R>
bool eval_vec_distance(const vec2<T> &a, const vec2<T> &b, R range) {
    if constexpr (C == Euclidean) {
        return calc_vec_distance<C, T, R>(a, b) <= range * range;
    } else {
        return calc_vec_distance<C, T, R>(a, b) <= range;
    }
}

struct vec2i_hasher {
    int size_x;
    int size_y;

    /**
     * @param x [0, x)
     * @param y [0, y)
     */
    vec2i_hasher(int x, int y) : size_x(x), size_y(y) {
    }

    void change(int p_size_x, int p_size_y) {
        this->size_x = p_size_x;
        this->size_y = p_size_y;
    }

    // ReSharper disable once CppMemberFunctionMayBeStatic
    [[nodiscard]] long long encode_from(int x, int y) const {
        assert(0 <= x && x < size_x);
        assert(0 <= y && y < size_y);
        return static_cast<long long>(x) * size_y + y;
    }

    [[nodiscard]] long long encode(const vec2<int> &v) const {
        return encode_from(v.x, v.y);
    }

    // ReSharper disable once CppMemberFunctionMayBeStatic
    [[nodiscard]] vec2<int> decode(long long value) const {
        assert(0 <= value && value < static_cast<long long>(size_x) * size_y);

        return {
            static_cast<int>(value / size_y),
            static_cast<int>(value % size_y),
        };
    }

    std::size_t operator()(const vec2<int> &v) const {
        return cast(encode(v), std::size_t);
    }
};

template<int X, int Y>
struct immutable_vec2i_hasher {
    // ReSharper disable once CppMemberFunctionMayBeStatic
    [[nodiscard]] long long encode_from(int x, int y) const {
        assert(0 <= x && x < X);
        assert(0 <= y && y < Y);
        return static_cast<long long>(x) * Y + y;
    }

    [[nodiscard]] long long encode(const vec2<int> &v) const {
        return encode_from(v.x, v.y);
    }

    // ReSharper disable once CppMemberFunctionMayBeStatic
    [[nodiscard]] vec2<int> decode(long long value) const {
        assert(0 <= value && value < static_cast<long long>(X) * Y);

        return {
            static_cast<int>(value / Y),
            static_cast<int>(value % Y),
        };
    }

    std::size_t operator()(const vec2<int> &v) const {
        return cast(encode(v), std::size_t);
    }
};

const vec2i dv[4] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};
// y+down, x+right, y-up, x-left
const std::pair<vec2i, char> dvw[4] = {{{0, 1}, 'D'}, {{1, 0}, 'R'}, {{0, -1}, 'U'}, {{-1, 0}, 'L'}};
