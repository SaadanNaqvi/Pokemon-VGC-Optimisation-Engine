#include "data_acq/util.hpp"

#include <fstream>
#include <sstream>

std::vector<std::string> split(const std::string& str, char delimiter) {
    std::vector<std::string> result;
    std::stringstream ss(str);
    std::string token;

    while (std::getline(ss, token, delimiter)) {
        result.push_back(token);
    }

    return result;
}

std::string dump_lines(const ojson& array, int indent) {
    const std::string pad(indent, ' ');
    std::string out;

    for (size_t i = 0; i < array.size(); i++) {
        out += pad + array[i].dump(-1, ' ', false, ojson::error_handler_t::replace);
        out += (i + 1 < array.size()) ? ",\n" : "\n";
    }

    return out;
}

bool write_json_lines(const std::string& path, const ojson& array) {
    std::ofstream file(path);
    if (!file) return false;

    file << "[\n" << dump_lines(array, 2) << "]\n";
    return static_cast<bool>(file);
}
