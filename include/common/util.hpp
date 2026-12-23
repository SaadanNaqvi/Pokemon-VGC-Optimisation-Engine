#pragma once

#include <nlohmann/json.hpp>
#include <string>
#include <vector>
#include <string_view>

#include "common/error_handler.hpp"

using ojson = nlohmann::ordered_json;

[[nodiscard]]
std::vector<std::string> split(std::string_view str, char delimiter);

[[nodiscard]]
std::string dump_lines(const ojson& array, int indent);

[[nodiscard]]
Result<void> write_json_lines(const std::string& path, const ojson& array);
