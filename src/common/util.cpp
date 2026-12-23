#include "common/util.hpp"

#include <fstream>

std::vector<std::string> split(std::string_view str, char delimiter){
    // Same behaviour as std::getline: no trailing empty token, "" -> no tokens.
    std::vector<std::string> result;

    for (size_t start = 0; start < str.size();) {
        const size_t end = str.find(delimiter, start);
        if (end == std::string_view::npos) {
            result.emplace_back(str.substr(start));
            break;
        }
        result.emplace_back(str.substr(start, end - start));
        start = end + 1;
    }

    return result;
}

std::string dump_lines(const ojson& array, int indent){
    const std::string pad(indent, ' ');
    std::string out;

    for (size_t i = 0; i < array.size(); i++) {
        out += pad + array[i].dump(-1, ' ', false, ojson::error_handler_t::replace);
        out += (i + 1 < array.size()) ? ",\n" : "\n";
    }

    return out;
}

Result<void> write_json_lines(const std::string& path, const ojson& array){
    std::ofstream file(path);
    if (!file) return std::unexpected(Error{ErrorCode::Io, "cannot open "+ path});

    file << "[\n" << dump_lines(array, 2) << "]\n";
    if(!file) return std::unexpected(Error{ErrorCode::Io, "write failed: "+path});
    return {};
}
