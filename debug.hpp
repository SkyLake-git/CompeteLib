#pragma once
#include <cstdio>
#include <iostream>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

#ifdef ONLINE_JUDGE
constexpr bool IS_ONLINE_JUDGE = true;
namespace debug_detail {
    template<class... T>
    void print(const char *, const char *, int, const T &...) {
    }

    template<class T>
    void print_array(const char *, const char *, int, const T *, std::size_t) {
    }
}
#define dbg(...) if constexpr (!IS_ONLINE_JUDGE) ::debug_detail::print(#__VA_ARGS__, __FILE__, __LINE__, __VA_ARGS__)
#define dbgarr(a, n) if constexpr (!IS_ONLINE_JUDGE) ::debug_detail::print_array(#a, __FILE__, __LINE__, a, n)
#define printf(...) if constexpr (!IS_ONLINE_JUDGE) std::fprintf(stderr, __VA_ARGS__)
#else
constexpr bool IS_ONLINE_JUDGE = false;

namespace debug_detail {
    template<class T> concept String = std::is_convertible_v<T, std::string_view>;
    template<class T> concept Range = std::ranges::range<const T> && !String<T>;
    template<class T> concept Tuple = requires { std::tuple_size<std::remove_cvref_t<T>>::value; };

    template<class T>
    void write(std::ostream &out, const T &v, int ind = 0);

    template<class... T>
    void write_joined(std::ostream &out, std::string_view sep, int ind, const T &... v) {
        bool f = true;
        (([&] {
            if (!f) out << sep;
            f = false;
            write(out, v, ind);
        }()), ...);
    }

    template<class T>
    void write(std::ostream &out, const T &v, int ind) {
        using U = std::remove_cvref_t<T>;
        if constexpr (String<T>) {
            out << '"';
            for (char c: std::string_view(v)) {
                if (c == '"' || c == '\\') out << '\\';
                out << c;
            }
            out << '"';
        } else if constexpr (std::same_as<U, std::nullptr_t>) out << "nullptr";
        else if constexpr (std::same_as<U, bool>) out << (v ? "true" : "false");
        else if constexpr (std::same_as<U, char>) out << '\'' << v << '\'';
        else if constexpr (std::is_arithmetic_v<U>) out << v;
        else if constexpr (requires { v.first; v.second; v.third; v.fourth; }) {
            out << '(';
            write_joined(out, ", ", ind, v.first, v.second, v.third, v.fourth);
            out << ')';
        } else if constexpr (requires { v.first; v.second; v.third; }) {
            out << '(';
            write_joined(out, ", ", ind, v.first, v.second, v.third);
            out << ')';
        } else if constexpr (requires { v.first; v.second; }) {
            out << '(';
            write_joined(out, ", ", ind, v.first, v.second);
            out << ')';
        } else if constexpr (requires { v.has_value(); *v; }) {
            if (v) {
                out << "Some(";
                write(out, *v, ind);
                out << ')';
            } else out << "None";
        } else if constexpr (requires
        {
            std::visit([](const auto &) {
            }, v);
        })
            std::visit([&](const auto &x) { write(out, x, ind); }, v);
        else if constexpr (std::same_as<U, std::monostate>) out << "monostate";
        else if constexpr (Range<T>) {
            out << '[';
            bool f = true;
            for (const auto &x: v) {
                out << (f ? "\n" : ",\n") << std::string(ind + 2, ' ');
                write(out, x, ind + 2);
                f = false;
            }
            if (!f) out << '\n' << std::string(ind, ' ');
            out << ']';
        } else if constexpr (Tuple<T>) {
            out << '(';
            std::apply([&](const auto &... x) { write_joined(out, ", ", ind, x...); }, v);
            out << ')';
        } else if constexpr (std::is_pointer_v<U>) {
            if (!v) out << "nullptr";
            else write(out, *v, ind);
        } else out << v;
    }

    template<class... T>
    void print(const char *names, const char *file, int line, const T &... v) {
        std::cerr << file << ':' << line << ": " << names << " = ";
        write_joined(std::cerr, ", ", 0, v...);
        std::cerr << '\n';
    }

    template<class T>
    void print_array(const char *names, const char *file, int line, const T *v, std::size_t n) {
        std::cerr << file << ':' << line << ": " << names << " = ";
        write(std::cerr, std::span(v, n));
        std::cerr << '\n';
    }
}

#define dbg(...) ::debug_detail::print(#__VA_ARGS__, __FILE__, __LINE__, __VA_ARGS__)
#define dbgarr(a, n) ::debug_detail::print_array(#a, __FILE__, __LINE__, a, n)
#define printf(...) std::fprintf(stderr, __VA_ARGS__)
#endif
