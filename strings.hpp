#pragma once
#include <algorithm>
#include <string>

inline std::string base_convert(const std::string &s, int n, int m) {
    unsigned long long v = 0;
    for (char c: s) v = v * n + (c - '0');
    std::string r;
    do {
        r.push_back(char(v % m + '0'));
        v /= m;
    } while (v);
    std::ranges::reverse(r);
    return r;
}
