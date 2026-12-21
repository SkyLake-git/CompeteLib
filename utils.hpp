#pragma once

#include <bits/stdc++.h>

#define No cout << "No\n"
#define Yes cout << "Yes\n"
#define zerofill(obj) memset(obj, 0, sizeof(obj))
#define nonefill(obj) memset(obj, -1, sizeof(obj))
#define inffill(obj) memset(obj, 0x3f, sizeof(obj))
#define cast(obj, t) static_cast<t>(obj)
#define cint(obj) static_cast<int>(obj)
#define cll(obj) static_cast<ll>(obj)
#define vin(var, vtype, size) vector<vtype> var(size);\
    for(int vi = 0; vi < size; ++vi){\
        cin >> var[vi];\
    }

#define noop [](auto &&...){}

constexpr int INF_INT = 0x3f3f3f3f;
constexpr long long INF_LL = 0x3f3f3f3f3f3f3f3f;

static std::mt19937_64 rnd_mt64(100);

struct stopwatch {
    std::chrono::time_point<std::chrono::steady_clock> start_time = std::chrono::steady_clock::now();

    stopwatch() = default;

    [[nodiscard]] long long elapsed_ms() const {
        return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start_time).
                count();
    }

    void reset() {
        start_time = std::chrono::steady_clock::now();
    }
};

namespace timer {
    static stopwatch _internal_stopwatch{};
    static long long _limit{};

    inline void start(long long limit) {
        _limit = limit;
        _internal_stopwatch.reset();
    }

    inline bool is_timeout() {
        return _internal_stopwatch.elapsed_ms() >= _limit;
    }

    inline void reset() {
        return _internal_stopwatch.reset();
    }
}

/**
 * [min_val, max_val]
 */
inline unsigned long long randl_range(unsigned long long min_val, unsigned long long max_val) {
    std::uniform_int_distribution get_rand_uni_int(min_val, max_val);
    return get_rand_uni_int(rnd_mt64);
}

/**
 * [min_val, max_val]
 */
inline unsigned int randi_range(unsigned int min_val, unsigned int max_val) {
    std::uniform_int_distribution get_rand_uni_int(min_val, max_val);
    return get_rand_uni_int(rnd_mt64);
}

inline long double randf() {
    return cast(randl_range(0, std::numeric_limits<unsigned long long>::max()),
                long double) / std::numeric_limits<unsigned long
               long>::max();
}

template<typename T>
bool chmax(T &a, const T &b) {
    if (a < b) {
        a = b;
        return true;
    }
    return false;
}

template<typename T>
bool chmin(T &a, const T &b) {
    if (a > b) {
        a = b;
        return true;
    }
    return false;
}

inline std::generator<int> range_bfs(int min, int max, int start) {
    co_yield start;
    for (int d = 1; d <= max - min; ++d) {
        int right = start + d;
        int left = start - d;

        if (right <= max)
            co_yield right;

        if (left >= min)
            co_yield left;
    }
}

// (min + max) / 2 から1ずつmin, maxに近づいていく数列を返す
inline std::generator<int> range_mid_bfs(int min, int max) {
    return range_bfs(min, max, (min + max) / 2);
}

inline std::string join(const std::string &delimiter, const std::vector<std::string> &target) {
    std::string res;
    for (int i = 0; i < static_cast<int>(target.size()) - 1; ++i) {
        res += target[i] + delimiter;
    }

    return res + target.back();
}

// [l1, r1], [l2, r2]
inline bool intersects_range(int l1, int r1, int l2, int r2) {
    return std::max(l1, l2) <= std::min(r1, r2);
}

// bypass clangd lifehack
#ifdef ONLINE_JUDGE
std::string format_patched(
    const std::string &fmt,
    const auto &... args) {
    return std::vformat(fmt, std::make_format_args(args...));
}
#else
#include <fmt/format.h>

std::string format_patched(
    const std::string &fmt,
    const auto &... args) {
    return fmt::format(fmt::runtime(fmt), args...);
}
#endif

inline std::string format_percentage(double value) {
    return format_patched("{:.1f}%", value * 100);
}

inline int getenv_int(const char *name, const int fallback) {
    const char *val = getenv(name);
    if (val == nullptr) {
        return fallback;
    }
    return std::stoi(val);
}

inline long long getenv_ll(const char *name, const long long fallback) {
    const char *val = getenv(name);
    if (val == nullptr) {
        return fallback;
    }
    return std::stoll(val);
}

inline double getenv_double(const char *name, const double fallback) {
    const char *val = getenv(name);
    if (val == nullptr) {
        return fallback;
    }
    return std::stod(val);
}

#define hyperparameter_int(val_name, env_name, fallback) const static int val_name = getenv_int(env_name, fallback)
#define hyperparameter_ll(val_name, env_name, fallback) const static long long val_name = getenv_ll(env_name, fallback)
#define hyperparameter_double(val_name, env_name, fallback) const static double val_name = getenv_double(env_name, fallback)

constexpr int E5 = 100'000;
constexpr int E6 = 1'000'000;
constexpr int E7 = 10'000'000;
constexpr int E8 = 100'000'000;
constexpr int E9 = 1'000'000'000;
constexpr long long E18 = 1'000'000'000'000'000'000;
