/**
 *    Name:         unordered_dense.h
 *    Description:  ankerl::unordered_dense's names over the standard library, for compiling DevilutionX's logic without it.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace ankerl::unordered_dense {

template <typename T>
struct hash : std::hash<T> {
};

template <typename K, typename V, typename H = hash<K>, typename E = std::equal_to<K>>
struct map : std::unordered_map<K, V, H, E> {
	using std::unordered_map<K, V, H, E>::unordered_map;
	std::vector<std::pair<K, V>> extract() &&
	{
		return std::vector<std::pair<K, V>>(this->begin(), this->end());
	}
};
template <typename K, typename V, typename H = hash<K>, typename E = std::equal_to<K>>
using segmented_map = std::unordered_map<K, V, H, E>;
template <typename K, typename H = hash<K>, typename E = std::equal_to<K>>
using set = std::unordered_set<K, H, E>;

} // namespace ankerl::unordered_dense
