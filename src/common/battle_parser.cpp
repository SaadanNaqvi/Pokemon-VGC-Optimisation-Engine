#include "common/battle_parser.hpp"

#include <string>

#include "common/battle_builder.hpp"
#include "common/util.hpp"

namespace{
    // value() throws on a wrong-typed field; this just gives ""
    std::string string_field(const ojson& j, const char* key){
        const auto it = j.find(key);
        return (it != j.end() && it->is_string()) ? it->get<std::string>() : std::string{};
    }
}

Result<BattleEntry> parse_battle_log(std::string_view log, std::string_view id, std::string_view format){
    BattleBuilder builder(id, format);

    for (size_t start = 0; start < log.size();){
        const size_t end = log.find('\n', start);
        if (end == std::string_view::npos){
            builder.feed(log.substr(start));
            break;
        }
        builder.feed(log.substr(start, end - start));
        start = end + 1;
    }

    return std::move(builder).finish();
}

Result<BattleEntry> parse_battle(std::string_view raw_replay_json){
    const ojson data = ojson::parse(raw_replay_json, nullptr, false);
    if (data.is_discarded()) return std::unexpected(Error{ErrorCode::Parse, "invalid JSON"});
    if (!data.contains("log") || !data["log"].is_string()){
        return std::unexpected(Error{ErrorCode::Format, "missing or non string 'log' field"});
    }

    return parse_battle_log(data["log"].get_ref<const std::string&>(), string_field(data, "id"), string_field(data, "format"));
}
