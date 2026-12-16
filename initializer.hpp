#pragma once
#include <gmp.h>
#include <iomanip>
#include <iostream>

namespace initializer {
#ifdef ONLINE_JUDGE
    static bool _synced_stdio = std::ios_base::sync_with_stdio(false);
    static bool _untied_cin = std::cin.tie(nullptr);
#endif

#ifdef COMPETE_ATCODER
    static bool _gmp_precision = []() {
        mpf_set_default_prec(256);
        return true;
    }();
#endif

    static bool _custom_cout = []() {
        std::cout << std::fixed << std::setprecision(15) << std::boolalpha;
        return true;
    }();
}
