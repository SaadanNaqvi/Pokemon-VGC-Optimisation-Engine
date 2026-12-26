#include "sim/mon.hpp"

#include <algorithm>

#include "common/util.hpp"

namespace{
    constexpr int kTotalPoints = 66;
    constexpr int kMaxPoints = 32;
    constexpr int kAtk = 1;
    constexpr int kDef = 2;
    constexpr int kSpa = 3;
    constexpr int kSpd = 4;
    constexpr int kSpe = 5;

    int nature_percent(const NatureData& nature, int stat){
        if (nature.plus == stat) return 110;
        if (nature.minus == stat) return 90;
        return 100;
    }

    // The stat a build attacks with: Atk or SpA by its damaging moves, Def for Body Press; -1 if it never attacks.
    int offensive_stat(const Dex& dex, const SpeciesData& species, const std::vector<std::string>& moves, const NatureData& nature){
        int physical = 0, special = 0, body_press = 0;
        for (const std::string& id : moves){
            const MoveData* move = dex.move(id);
            if (!move || move->category == Category::Status) continue;
            if (move->id == "bodypress") body_press++;
            else if (move->off_stat >= 0 || move->id == "foulplay") continue;
            else if (move->category == Category::Physical) physical++;
            else special++;
        }
        if (body_press > 0 && body_press >= physical && body_press >= special) return kDef;
        if (physical == 0 && special == 0) return -1;
        if (physical != special) return physical > special ? kAtk : kSpa;
        if (nature.plus == kAtk || nature.plus == kSpa) return nature.plus;
        return species.base[kAtk] >= species.base[kSpa] ? kAtk : kSpa;
    }
}

bool Mon::has_type(const std::string& type) const{
    return std::find(types.begin(), types.end(), type) != types.end();
}

Stats champion_stats(const SpeciesData& species, const Stats& spread, const NatureData& nature){
    Stats stats{};
    stats[0] = species.base[0] + spread[0] + 75;
    for (int i = kAtk; i <= kSpe; i++){
        const auto s = static_cast<size_t>(i);
        stats[s] = (species.base[s] + spread[s] + 20) * nature_percent(nature, i) / 100;
    }
    return stats;
}

Result<Stats> optimal_spread(const Dex& dex, const Build& build){
    const SpeciesData* species = dex.species(build.species);
    if (!species) return std::unexpected(Error{ErrorCode::Parse, "unknown species '" + build.species + "'"});
    const NatureData* nature_data = dex.nature(build.nature);
    if (!nature_data) return std::unexpected(Error{ErrorCode::Parse, "unknown nature '" + build.nature + "' on " + build.species});
    const NatureData& nature = *nature_data;

    std::vector<std::string> moves;
    for (const std::string& m : build.moves) moves.push_back(to_id(m));

    Stats spread{};
    int remaining = kTotalPoints;
    const auto give = [&](int stat, int amount){
        if (stat < 0 || nature.minus == stat) return;
        const auto s = static_cast<size_t>(stat);
        const int points = std::min({amount, kMaxPoints - spread[s], remaining});
        spread[s] += points;
        remaining -= points;
    };

    const int attack = offensive_stat(dex, *species, moves, nature);
    const std::string item = to_id(build.item);
    const bool bulky = nature.plus == kDef || nature.plus == kSpd || item == "assaultvest" || item == "eviolite";
    const bool wants_speed = std::find(moves.begin(), moves.end(), "trickroom") == moves.end() && nature.minus != kSpe;
    const int weaker_defence = species->base[kDef] <= species->base[kSpd] ? kDef : kSpd;
    const int defence = nature.plus == kDef || nature.plus == kSpd ? nature.plus : weaker_defence;

    if (bulky){
        give(0, kMaxPoints);
        give(defence, kMaxPoints);
        give(attack, kMaxPoints);
        if (wants_speed) give(kSpe, kMaxPoints);
    }
    else{
        give(attack, kMaxPoints);
        if (wants_speed) give(kSpe, kMaxPoints);
        give(0, kMaxPoints);
    }
    give(defence, kMaxPoints);
    for (int stat = 0; stat < 6; stat++) give(stat, kMaxPoints);
    return spread;
}

Result<Mon> make_mon(const Dex& dex, const Build& build){
    const SpeciesData* species = dex.species(build.species);
    if (!species) return std::unexpected(Error{ErrorCode::Parse, "unknown species '" + build.species + "'"});
    const NatureData* nature = dex.nature(build.nature);
    if (!nature) return std::unexpected(Error{ErrorCode::Parse, "unknown nature '" + build.nature + "' on " + build.species});

    const auto spread = optimal_spread(dex, build);
    if (!spread) return std::unexpected(spread.error());

    Mon mon;
    mon.species = species;
    mon.types = species->types;
    mon.spread = *spread;
    mon.nature = build.nature;
    mon.stats = champion_stats(*species, *spread, *nature);
    mon.item = to_id(build.item);
    mon.ability = build.ability.empty() ? to_id(species->abilities.empty() ? "" : species->abilities.front()) : to_id(build.ability);
    for (const std::string& m : build.moves) mon.moves.push_back(to_id(m));
    return mon;
}

bool mega_evolve(const Dex& dex, Mon& mon){
    if (mon.megaed || !mon.species) return false;
    const SpeciesData* forme = dex.mega_forme(*mon.species, mon.item);
    const NatureData* nature = dex.nature(mon.nature);
    if (!forme || !nature) return false;

    mon.species = forme;
    mon.types = forme->types;
    mon.stats = champion_stats(*forme, mon.spread, *nature);
    mon.ability = forme->abilities.empty() ? mon.ability : to_id(forme->abilities.front());
    mon.megaed = true;
    return true;
}
