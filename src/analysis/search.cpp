#include "analysis/search.hpp"

#include <algorithm>
#include <set>

namespace{
    [[nodiscard]]
    bool contains(const std::vector<std::string>& names, const std::string& name){
        return std::find(names.begin(), names.end(), name) != names.end();
    }

    [[nodiscard]]
    Result<void> validate(const UsageTable& usage, const SearchConfig& config){
        const auto fail = [](const std::string& message){ return std::unexpected(Error{ErrorCode::Parse, message}); };
        if (config.team_size == 0) return fail("team_size must be at least 1");
        if (config.beam_width == 0) return fail("beam_width must be at least 1");
        if (config.seed.size() > config.team_size) return fail("seed has more Pokemon than the team size");

        for (size_t i = 0; i < config.seed.size(); ++i){
            const std::string& name = config.seed[i];
            if (!usage.contains(name)) return fail("unknown pokemon '" + name + "'");
            if (std::find(config.seed.begin(), config.seed.begin() + static_cast<std::ptrdiff_t>(i), name) != config.seed.begin() + static_cast<std::ptrdiff_t>(i)){
                return fail("duplicate pokemon '" + name + "' in the seed");
            }
            if (contains(config.banned, name)) return fail("'" + name + "' is both seeded and banned");
        }
        return {};
    }

    [[nodiscard]]
    bool has_build_data(const SetTable& sets, const std::string& name, int min_games){
        if (min_games <= 0) return true;
        const auto it = sets.find(name);
        if (it == sets.end()) return false;
        return std::any_of(it->second.builds.begin(), it->second.builds.end(), [&](const BuildEntry& b){ return b.second.games >= min_games; });
    }

    [[nodiscard]]
    std::vector<std::string> candidates(const UsageTable& usage, const SetTable& sets, const SearchConfig& config){
        std::vector<std::pair<std::string, int>> pool;
        for (const auto& [name, u] : usage){
            if (u.used < config.min_used || u.used == 0) continue;
            if (contains(config.banned, name) || contains(config.seed, name)) continue;
            if (!has_build_data(sets, name, config.min_build_games)) continue;
            pool.emplace_back(name, u.used);
        }
        std::sort(pool.begin(), pool.end(), [](const auto& a, const auto& b){
            return a.second != b.second ? a.second > b.second : a.first < b.first;
        });
        if (pool.size() > config.candidate_pool) pool.resize(config.candidate_pool);

        std::vector<std::string> names;
        for (const auto& [name, used] : pool) names.push_back(name);
        return names;
    }

    [[nodiscard]]
    std::string team_key(std::vector<std::string> members){
        std::sort(members.begin(), members.end());
        std::string key;
        for (const std::string& m : members) key += m + "|";
        return key;
    }

    [[nodiscard]]
    bool buildable(const SetTable& sets, const ScoredTeam& team, const SearchConfig& config){
        if (config.min_build_games <= 0) return true;
        const std::vector<ChosenBuild> builds = assign_builds(sets, team.members, config.min_build_games);
        for (const ChosenBuild& b : builds){
            if (!b.has_build && !contains(config.seed, b.species)) return false;
        }
        return true;
    }

    bool better(const ScoredTeam& a, const ScoredTeam& b){
        if (a.score.total != b.score.total) return a.score.total > b.score.total;
        return team_key(a.members) < team_key(b.members);
    }
}

Result<std::vector<ScoredTeam>> search_teams(const TeamScorer& scorer, const UsageTable& usage, const SetTable& sets, const SearchConfig& config){
    if (const auto ok = validate(usage, config); !ok) return std::unexpected(ok.error());

    const std::vector<std::string> pool = candidates(usage, sets, config);
    if (config.seed.size() + pool.size() < config.team_size){
        return std::unexpected(Error{ErrorCode::Parse, "only " + std::to_string(config.seed.size() + pool.size()) + " Pokemon available for a team of " + std::to_string(config.team_size) + " (lower min_used or min_build_games, or raise candidate_pool)"});
    }

    std::vector<ScoredTeam> beam{{config.seed, scorer.score(config.seed)}};
    for (size_t size = config.seed.size(); size < config.team_size; ++size){
        std::vector<ScoredTeam> next;
        std::set<std::string> seen;
        for (const ScoredTeam& partial : beam){
            for (const std::string& name : pool){
                if (contains(partial.members, name)) continue;

                std::vector<std::string> members = partial.members;
                members.push_back(name);
                if (!seen.insert(team_key(members)).second) continue;

                TeamScore score = scorer.score(members);
                next.push_back({std::move(members), std::move(score)});
            }
        }
        const bool last = size + 1 == config.team_size;
        std::sort(next.begin(), next.end(), better);
        if(last){
            std::vector<ScoredTeam> valid;
            for (ScoredTeam& t : next){
                if (valid.size() == config.results) break;
                if (buildable(sets, t, config)) valid.push_back(std::move(t));
            }
            next = std::move(valid);
        }
        else if (next.size() > config.beam_width) next.resize(config.beam_width);
        beam = std::move(next);
    }

    if (beam.size() > config.results) beam.resize(config.results);
    return beam;
}
