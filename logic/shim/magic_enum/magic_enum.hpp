/**
 *    Name:         magic_enum.hpp
 *    Description:  The part of magic_enum DevilutionX's tables use: an enumerator from its name, and the names, as GCC prints them.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>
#include <type_traits>
#include <utility>

namespace magic_enum {

namespace customize {
template <typename E>
struct enum_range {
	static constexpr int min = 0;
	static constexpr int max = 200;
};
} // namespace customize

namespace detail {

template <auto V>
constexpr std::string_view name_of()
{
	std::string_view text = __PRETTY_FUNCTION__;
	text = text.substr(text.find("V = ") + 4);
	text = text.substr(0, text.find_first_of(";]"));
	/* A value with no name is printed as "(type)5". */
	if (text.empty() || text[0] == '(' || (text[0] >= '0' && text[0] <= '9') || text[0] == '-')
		return {};
	const size_t at = text.rfind("::");
	return at == std::string_view::npos ? text : text.substr(at + 2);
}

/* Its own copy of each name, so that the whole signature it is cut from isn't left in the program. */
template <auto V, size_t... I>
constexpr std::array<char, sizeof...(I) + 1> chars_of(std::index_sequence<I...>)
{
	return { name_of<V>()[I]..., '\0' };
}

template <auto V>
constexpr auto chars = chars_of<V>(std::make_index_sequence<name_of<V>().size()>());

template <auto V>
constexpr std::string_view short_name_of()
{
	if constexpr (name_of<V>().empty())
		return {};
	else
		return { chars<V>.data(), chars<V>.size() - 1 };
}

template <typename E>
constexpr bool is_flags = requires { requires customize::enum_range<E>::is_flags; };

template <typename E>
constexpr long long value_at(size_t i)
{
	if constexpr (is_flags<E>)
		return i == 0 ? 0 : 1LL << (i - 1);
	else
		return static_cast<long long>(customize::enum_range<E>::min) + static_cast<long long>(i);
}

template <typename E>
constexpr size_t range_size()
{
	if constexpr (is_flags<E>)
		return sizeof(E) * 8 + 1;
	else {
		long long last = customize::enum_range<E>::max;
		const long long most = std::is_signed_v<std::underlying_type_t<E>> ? (1LL << (sizeof(E) * 8 - 1)) - 1 : (1LL << (sizeof(E) * 8)) - 1;
		last = last > most ? most : last;
		return static_cast<size_t>(last - customize::enum_range<E>::min + 1);
	}
}

template <typename E, size_t... I>
constexpr std::array<std::string_view, sizeof...(I)> names_of(std::index_sequence<I...>)
{
	return { short_name_of<static_cast<E>(value_at<E>(I))>()... };
}

template <typename E>
constexpr auto names = names_of<E>(std::make_index_sequence<range_size<E>()>());

template <typename E>
constexpr size_t count = [] {
	size_t n = 0;
	for (std::string_view name : names<E>)
		n += name.empty() ? 0 : 1;
	return n;
}();

template <typename E>
constexpr std::array<E, count<E>> values = [] {
	std::array<E, count<E>> all {};
	size_t n = 0;
	for (size_t i = 0; i < names<E>.size(); i++)
		if (!names<E>[i].empty())
			all[n++] = static_cast<E>(value_at<E>(i));
	return all;
}();

} // namespace detail

template <typename E>
constexpr std::optional<E> enum_cast(std::string_view name)
{
	for (size_t i = 0; i < detail::names<E>.size(); i++)
		if (!name.empty() && detail::names<E>[i] == name)
			return static_cast<E>(detail::value_at<E>(i));
	return std::nullopt;
}

template <typename E>
constexpr std::string_view enum_name(E value)
{
	for (size_t i = 0; i < detail::names<E>.size(); i++)
		if (detail::value_at<E>(i) == static_cast<long long>(value))
			return detail::names<E>[i];
	return {};
}

template <typename E>
constexpr const std::array<E, detail::count<E>> &enum_values()
{
	return detail::values<E>;
}

template <typename E, typename F>
constexpr void enum_for_each(F &&function)
{
	for (E value : detail::values<E>)
		function(value);
}

} // namespace magic_enum
