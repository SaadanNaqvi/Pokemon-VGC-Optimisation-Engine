#pragma once

#include <nlohmann/json.hpp>
#include <string>
#include <vector>
#include <string_view>

#include "common/error_handler.hpp"

using ojson = nlohmann::ordered_json;

// Showdown's toID: lowercase letters and digits only ("Mr. Mime-Galar" -> "mrmimegalar")
[[nodiscard]]
std::string to_id(std::string_view s);

// j[key] as T, or `fallback` if absent or null. Throws only if the key exists with the wrong type.
template <typename T>
T json_or(const ojson& j, const char* key, T fallback){
    const auto it = j.find(key);
    if (it == j.end() || it->is_null()) return fallback;
    return it->get<T>();
}

[[nodiscard]]
std::vector<std::string> split(std::string_view str, char delimiter);

[[nodiscard]]
std::string dump_lines(const ojson& array, int indent);

[[nodiscard]]
Result<void> write_json_lines(const std::string& path, const ojson& array);
