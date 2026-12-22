#pragma once

#include <nlohmann/json.hpp>
#include <string>
#include <vector>

using ojson = nlohmann::ordered_json;

std::vector<std::string> split(const std::string& str, char delimiter);

std::string dump_lines(const ojson& array, int indent);

bool write_json_lines(const std::string& path, const ojson& array);
