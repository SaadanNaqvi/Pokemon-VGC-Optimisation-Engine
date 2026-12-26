#include "analysis/bring.hpp"

#include <algorithm>

namespace{
    [[nodiscard]]
    Result<void> check_names(const UsageTable& usage, const std::vector<std::string>& names, const char* whose){
        for (size_t i = 0; i < names.size(); i++){
            if (!usage.contains(names[i])) return std::unexpected(Error{ErrorCode::Parse, "unknown pokemon '" + names[i] + "' in " + whose + " team (names are case sensitive, e.g. Rillaboom)"});
            if (std::find(names.begin(), names.begin() + static_cast<std::ptrdiff_t>(i), names[i]) != names.begin() + static_cast<std::ptrdiff_t>(i)){
                return std::unexpected(Error{ErrorCode::Parse, "duplicate pokemon '" + names[i] + "' in " + whose + " team"});
            }
        }
        return {};
    }

    [[nodiscard]]
    std::vector<MetaEntry> threats_from(const UsageTable& usage, const std::vector<std::string>& theirs, bool by_lead){
        std::vector<MetaEntry> threats;
        double total = 0;
        for (const std::string& name : theirs){
            const UsageStats& u = usage.at(name);
            const double rate = u.in_team == 0 ? 0.0 : static_cast<double>(by_lead ? u.lead : u.used) / u.in_team;
            threats.push_back({name, rate});
            total += rate;
        }
        for (MetaEntry& t : threats) t.weight = total > 0 ? t.weight / total : 1.0 / static_cast<double>(threats.size());
        return threats;
    }
}

Result<std::vector<BringChoice>> select_bring(const TeamScorer& scorer, const UsageTable& usage, const std::vector<std::string>& mine, const std::vector<std::string>& theirs, const BringConfig& config){
    if (config.bring_size == 0) return std::unexpected(Error{ErrorCode::Parse, "bring_size must be at least 1"});
    if (mine.size() < config.bring_size) return std::unexpected(Error{ErrorCode::Parse, "your team has " + std::to_string(mine.size()) + " Pokemon, fewer than the " + std::to_string(config.bring_size) + " to bring"});
    if (theirs.empty()) return std::unexpected(Error{ErrorCode::Parse, "the opposing team is empty"});
    if (const auto ok = check_names(usage, mine, "your"); !ok) return std::unexpected(ok.error());
    if (const auto ok = check_names(usage, theirs, "the opposing"); !ok) return std::unexpected(ok.error());

    const std::vector<MetaEntry> threats = threats_from(usage, theirs, config.by_lead);

    std::vector<BringChoice> choices;
    std::vector<size_t> pick(config.bring_size);
    const auto choose = [&](auto&& self, size_t start, size_t depth) -> void{
        if (depth == config.bring_size){
            std::vector<std::string> members;
            for (size_t i : pick) members.push_back(mine[i]);
            TeamScore score = scorer.score_against(members, threats);
            choices.push_back({std::move(members), std::move(score)});
            return;
        }
        for (size_t i = start; i < mine.size(); i++){
            pick[depth] = i;
            self(self, i + 1, depth + 1);
        }
    };
    choose(choose, 0, 0);

    std::sort(choices.begin(), choices.end(), [](const BringChoice& a, const BringChoice& b){
        if (a.score.total != b.score.total) return a.score.total > b.score.total;
        return a.members < b.members;
    });
    if (choices.size() > config.results) choices.resize(config.results);
    return choices;
}
