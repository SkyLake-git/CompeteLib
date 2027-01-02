#pragma once
#include <concepts>
#include <ranges>
#include <type_traits>
#include <utility>

template<class T> concept Arithmetic = std::is_arithmetic_v<T>;
template<class T> concept Integral = std::is_integral_v<T>;
template<class T> concept FloatingPoint = std::is_floating_point_v<T>;

template<class F, class... A>
concept Callable = requires(F &&f, A &&... a) { std::forward<F>(f)(std::forward<A>(a)...); };

template<class F, class R, class... A>
concept Function = Callable<F, A...> && (std::is_void_v<R> || requires(F &&f, A &&... a)
{
    { std::forward<F>(f)(std::forward<A>(a)...) } -> std::convertible_to<R>;
});

template<class F, class... A> concept Predicate = Function<F, bool, A...>;
template<class C, class A, class B = A> concept Comparator = Predicate<C, const A&, const B&>;
template<class C, class A, class B = A> concept BiComparator = Comparator<C, A, B> && Comparator<C, B, A>;

template<class R> concept InputRange = std::ranges::input_range<R>;

template<class R>
concept NonCStringRange = InputRange<R> && (
                              !std::is_bounded_array_v<std::remove_cvref_t<R>> ||
                              !std::same_as<std::remove_cv_t<std::remove_extent_t<std::remove_cvref_t<R>>>, char>);

template<class O, class T>
concept Iterable = std::ranges::range<O> && std::convertible_to<std::ranges::range_reference_t<O>, T>;

enum DistanceAlgo { Euclidean, Manhattan };
