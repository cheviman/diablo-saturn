/**
 *    Name:         prelude.h
 *    Description:  Before every source. A small std::format in place of the library's: "{}" and "{:...}" for text and integers, the specification left out. The library's own is 45 KB.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <array>
#include <chrono>
#include <concepts>
#include <cstdint>
#include <format>
#include <iomanip>
#include <iostream>
#include <memory>
#include <ostream>
#include <sstream>
#include <random>
#include <string>
#include <string_view>
#include <type_traits>

namespace std {

struct __small_arg {
	string text;
};

template <typename T>
__small_arg __small_make(const T &value)
{
	if constexpr (is_same_v<T, bool>)
		return { value ? "true" : "false" };
	else if constexpr (is_same_v<T, char>)
		return { string(1, value) };
	else if constexpr (is_enum_v<T>)
		return { to_string(static_cast<int>(value)) };
	else if constexpr (integral<T>)
		return { to_string(value) };
	else if constexpr (floating_point<T>)
		return { to_string(static_cast<int>(value)) };
	else if constexpr (is_convertible_v<const T &, string_view>)
		return { string(string_view(value)) };
	else
		return { "?" };
}

struct small_format_args {
	const __small_arg *args;
	size_t count;
};

template <size_t N>
struct __small_store {
	array<__small_arg, N> args;
	operator small_format_args() const { return { args.data(), N }; }
};

template <typename... Args>
__small_store<sizeof...(Args)> small_make_format_args(Args &&...args)
{
	return { { __small_make(args)... } };
}

string small_vformat(string_view fmt, small_format_args args);

template <typename... Args>
struct __small_format_string {
	string_view text;
	template <typename T>
	    requires convertible_to<const T &, string_view>
	constexpr __small_format_string(const T &value)
	    : text(value)
	{
	}
	constexpr string_view get() const { return text; }
};
template <typename... Args>
using small_format_string = __small_format_string<type_identity_t<Args>...>;

template <typename... Args>
string small_format(small_format_string<Args...> fmt, Args &&...args)
{
	return small_vformat(fmt.get(), small_make_format_args(args...));
}

template <typename Out, typename... Args>
Out small_format_to(Out out, small_format_string<Args...> fmt, Args &&...args)
{
	for (char c : small_vformat(fmt.get(), small_make_format_args(args...)))
		*out++ = c;
	return out;
}

/* The C++ library's opens a file of the system's and brings the locales in. */
struct small_random_device {
	using result_type = unsigned;
	static constexpr result_type min() { return 0; }
	static constexpr result_type max() { return ~0U; }
	result_type operator()() { return state = state * 1664525U + 1013904223U; }
	double entropy() const { return 0; }
	unsigned state = 1;
};

} // namespace std

#define random_device small_random_device
#define format_string small_format_string
#define make_format_args small_make_format_args
#define vformat small_vformat
#define format_to small_format_to
#define format small_format
