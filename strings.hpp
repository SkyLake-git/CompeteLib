#pragma once
#include <algorithm>
#include <string>

inline std::string base_convert(const std::string &str, const int n, const int m) {
    unsigned long long sum = 0;
    for (char c: str) {
        sum = sum * n + (c - '0');
    }
    std::string res;
    do {
        unsigned long long num = sum % m;
        res.push_back(static_cast<char>(num + '0'));
        sum /= m;
    } while (sum);

    std::reverse(res.begin(), res.end());
    return res;
}
