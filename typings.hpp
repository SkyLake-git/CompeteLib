#pragma once
#include <concepts>
#include <ranges>
#include <type_traits>
#include <utility>

template<typename T>
concept Arithmetic = std::is_arithmetic_v<T>;

template<typename T>
concept Integral = std::is_integral_v<T>;

template<typename T>
concept FloatingPoint = std::is_floating_point_v<T>;

template<typename F, typename... Args>
concept Callable = requires(F &&f, Args &&...args) {
    std::forward<F>(f)(std::forward<Args>(args)...);
};

template<typename F, typename R, typename... Args>
concept Function = Callable<F, Args...> && (
    std::is_void_v<R> ||
    requires(F &&f, Args &&...args) {
        { std::forward<F>(f)(std::forward<Args>(args)...) } -> std::convertible_to<R>;
    }
);

template<typename F, typename... Args>
concept Predicate = Function<F, bool, Args...>;

template<typename C, typename A, typename B = A>
concept Comparator = Predicate<C, const A &, const B &>;

template<typename C, typename A, typename B = A>
concept BiComparator = Comparator<C, A, B> && Comparator<C, B, A>;

template<typename R>
concept InputRange = std::ranges::input_range<R>;

template<typename R>
concept NonCStringRange =
        InputRange<R> &&
        (!std::is_bounded_array_v<std::remove_cvref_t<R>> ||
         !std::is_same_v<std::remove_cv_t<std::remove_extent_t<std::remove_cvref_t<R>>>, char>);

template<typename O, typename T>
concept Iterable =
        std::ranges::range<O> &&
        std::convertible_to<std::ranges::range_reference_t<O>, T>;

enum DistanceAlgo {
    Euclidean,
    Manhattan
};
