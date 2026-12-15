#pragma once
#include <concepts>
#include <ranges>
#include <type_traits>

template<typename T>
concept Arithmetic = std::is_arithmetic_v<T>;

template<typename T>
concept Integral = std::is_integral_v<T>;

template<typename T>
concept FloatingPoint = std::is_floating_point_v<T>;

template<typename F, typename... Args>
concept Callable = std::invocable<F, Args...>;

template<typename F, typename R, typename... Args>
concept Function = std::invocable<F, Args...> &&
                   std::is_invocable_r_v<R, F, Args...>;

template<typename F, typename... Args>
concept Predicate = std::predicate<F, Args...>;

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
