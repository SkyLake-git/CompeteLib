#pragma once

template<class T1, class T2, class T3>
struct triplet {
    T1 first{};
    T2 second{};
    T3 third{};
    triplet() = default;

    triplet(T1 a, T2 b, T3 c) : first(a), second(b), third(c) {
    }

    auto operator<=>(const triplet &) const = default;
};

template<class T1, class T2, class T3, class T4>
struct quadruplet {
    T1 first{};
    T2 second{};
    T3 third{};
    T4 fourth{};
    quadruplet() = default;

    quadruplet(T1 a, T2 b, T3 c, T4 d) : first(a), second(b), third(c), fourth(d) {
    }

    auto operator<=>(const quadruplet &) const = default;
};
