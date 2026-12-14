#pragma once

#include <cstdio>
#include <iostream>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <ranges>
#include <vector>

#ifdef ONLINE_JUDGE
namespace debug_detail {
    template<typename... T>
    void print(const char *names, const char *file, int line, const T &... value) {
    }

    template<typename T>
    void print_array(
        const char *names,
        const char *file,
        int line,
        const T *value,
        std::size_t size
    ) {
    }
}
#else
namespace debug_detail {
    template<typename T>
    using plain_t = std::remove_cv_t<std::remove_reference_t<T>>;

    template<typename T>
    concept String = std::is_convertible_v<T, std::string_view>;

    template<typename T>
    concept Range = std::ranges::range<const T> && !String<T>;

    template<typename T>
    concept Tuple = requires
    {
        std::tuple_size<plain_t<T>>::value;
    };

    template<typename T>
    void write(std::ostream &out, const T &value, int indent = 0);

    inline void write_indent(std::ostream &out, int indent) {
        for (int i = 0; i < indent; ++i) {
            out.put(' ');
        }
    }

    template<typename... T>
    void write_joined(std::ostream &out, std::string_view separator, int indent, const T &... value) {
        bool first = true;
        (([&] {
            if (!first) out << separator;
            first = false;
            write(out, value, indent);
        }()), ...);
    }

    inline void write_string(std::ostream &out, std::string_view value) {
        out << '"';
        for (char c: value) {
            if (c == '"' || c == '\\') out << '\\';
            out << c;
        }
        out << '"';
    }

    template<typename T>
    void write_tuple(std::ostream &out, const T &value, int indent) {
        out << '(';
        std::apply([&](const auto &... item) {
            write_joined(out, ", ", indent, item...);
        }, value);
        out << ')';
    }

    template<typename T>
    void write(std::ostream &out, const T &value, int indent) {
        using U = plain_t<T>;
        if constexpr (String<T>) {
            write_string(out, std::string_view(value));
        } else if constexpr (std::is_same_v<U, std::nullptr_t>) {
            out << "nullptr";
        } else if constexpr (std::is_same_v<U, bool>) {
            out << (value ? "true" : "false");
        } else if constexpr (std::is_same_v<U, char>) {
            out << '\'' << value << '\'';
        } else if constexpr (std::is_arithmetic_v<U>) {
            out << value;
        } else if constexpr (requires { value.first; value.second; value.third; value.fourth; }) {
            out << '(';
            write_joined(out, ", ", indent, value.first, value.second, value.third, value.fourth);
            out << ')';
        } else if constexpr (requires { value.first; value.second; value.third; }) {
            out << '(';
            write_joined(out, ", ", indent, value.first, value.second, value.third);
            out << ')';
        } else if constexpr (requires { value.first; value.second; }) {
            out << '(';
            write_joined(out, ", ", indent, value.first, value.second);
            out << ')';
        } else if constexpr (requires { value.has_value(); *value; }) {
            if (value) {
                out << "Some(";
                write(out, *value, indent);
                out << ')';
            } else {
                out << "None";
            }
        } else if constexpr (requires
        {
            std::visit([](const auto &) {
            }, value);
        }) {
            std::visit([&](const auto &item) { write(out, item, indent); }, value);
        } else if constexpr (std::is_same_v<U, std::monostate>) {
            out << "monostate";
        } else if constexpr (Range<T>) {
            out << '[';
            bool first = true;
            for (const auto &item: value) {
                out << (first ? "\n" : ",\n");
                write_indent(out, indent + 2);
                write(out, item, indent + 2);
                first = false;
            }
            if (!first) {
                out << '\n';
                write_indent(out, indent);
            }
            out << ']';
        } else if constexpr (Tuple<T>) {
            write_tuple(out, value, indent);
        } else if constexpr (std::is_pointer_v<U>) {
            if (value == nullptr) out << "nullptr";
            else write(out, *value, indent);
        } else {
            out << value;
        }
    }

    template<typename... T>
    void print(const char *names, const char *file, int line, const T &... value) {
        std::cerr << file << ':' << line << ": " << names << " = ";
        write_joined(std::cerr, ", ", 0, value...);
        std::cerr << '\n';
    }

    template<typename T>
    void print_array(
        const char *names,
        const char *file,
        int line,
        const T *value,
        std::size_t size
    ) {
        std::cerr << file << ':' << line << ": " << names << " = ";
        write(std::cerr, std::span(value, size));
        std::cerr << '\n';
    }
}
#endif

#ifdef ONLINE_JUDGE
#define dbg(...) \
    if constexpr(!IS_ONLINE_JUDGE) ::debug_detail::print(#__VA_ARGS__, __FILE__, __LINE__, __VA_ARGS__)
#define dbgarr(array, size) if constexpr(!IS_ONLINE_JUDGE) ::debug_detail::print_array(#array, __FILE__, __LINE__, array, size)
#define printf(...) if constexpr(!IS_ONLINE_JUDGE) std::fprintf(stderr, __VA_ARGS__)

#else
#define dbg(...) ::debug_detail::print(#__VA_ARGS__, __FILE__, __LINE__, __VA_ARGS__)
#define dbgarr(array, size) ::debug_detail::print_array(#array, __FILE__, __LINE__, array, size)
#define printf(...) std::fprintf(stderr, __VA_ARGS__)
#endif
#ifdef ONLINE_JUDGE
constexpr bool IS_ONLINE_JUDGE = true;
#else
constexpr bool IS_ONLINE_JUDGE = false;
#endif
