#include "sim/calc.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace{
    constexpr int kLevel = 50;
    constexpr int kAtk = 1;
    constexpr int kDef = 2;
    constexpr int kSpa = 3;
    constexpr int kSpd = 4;

    const std::unordered_map<std::string, std::string> kTypeItems = {
        {"charcoal", "Fire"}, {"mysticwater", "Water"}, {"miracleseed", "Grass"}, {"magnet", "Electric"},
        {"nevermeltice", "Ice"}, {"blackbelt", "Fighting"}, {"poisonbarb", "Poison"}, {"softsand", "Ground"},
        {"sharpbeak", "Flying"}, {"twistedspoon", "Psychic"}, {"silverpowder", "Bug"}, {"hardstone", "Rock"},
        {"spelltag", "Ghost"}, {"dragonfang", "Dragon"}, {"blackglasses", "Dark"}, {"metalcoat", "Steel"},
        {"silkscarf", "Normal"}, {"fairyfeather", "Fairy"},
    };

    const std::unordered_map<std::string, std::string> kAbsorb = {
        {"levitate", "Ground"}, {"eartheater", "Ground"}, {"flashfire", "Fire"}, {"wellbakedbody", "Fire"},
        {"waterabsorb", "Water"}, {"stormdrain", "Water"}, {"dryskin", "Water"}, {"voltabsorb", "Electric"},
        {"lightningrod", "Electric"}, {"motordrive", "Electric"}, {"sapsipper", "Grass"},
    };

    // Moves whose power depends on the battle: rough averages for a Reg M-D game.
    const std::unordered_map<std::string, double> kPower = {
        {"lastrespects", 100}, {"ragefist", 70}, {"facade", 70}, {"hex", 65}, {"acrobatics", 55}, {"knockoff", 80},
        {"gyroball", 70}, {"heavyslam", 80}, {"heatcrash", 80}, {"grassknot", 80}, {"lowkick", 80}, {"hardpress", 70},
    };

    bool is_one_of(const std::string& value, std::initializer_list<const char*> options){
        return std::any_of(options.begin(), options.end(), [&](const char* o){ return value == o; });
    }

    bool ignores_abilities(const Mon& attacker){
        return is_one_of(attacker.ability, {"moldbreaker", "teravolt", "turboblaze"});
    }
}

bool is_grounded(const Mon& mon){
    return !mon.has_type("Flying") && mon.ability != "levitate" && mon.item != "airballoon";
}

int boosted_stat(const Mon& mon, int stat){
    const int stage = mon.boosts[static_cast<size_t>(stat)];
    const int base = mon.stats[static_cast<size_t>(stat)];
    return stage >= 0 ? base * (2 + stage) / 2 : base * 2 / (2 - stage);
}

double move_hits(const MoveData& move){
    if (move.hits_max <= 1) return 1.0;
    if (move.hits_min == 2 && move.hits_max == 5) return 3.1;
    return (move.hits_min + move.hits_max) / 2.0;
}

double move_accuracy(const MoveData& move, const Mon& attacker){
    if (move.accuracy == 0) return 1.0;
    double accuracy = move.accuracy / 100.0;
    if (attacker.ability == "compoundeyes") accuracy *= 1.3;
    return std::min(1.0, accuracy);
}

Damage calc_damage(const Dex& dex, const Mon& attacker, const Mon& defender, const MoveData& move, const CalcContext& ctx){
    constexpr Damage kNone{0, 0, 0, true};
    if (move.category == Category::Status) return kNone;
    if (move.fixed_damage || move.ohko) return {0.15, 0.15, 0.15, false};

    const bool breaks = ignores_abilities(attacker);
    std::string type = move.type;
    double power = move.power;
    if (power == 0){
        const auto it = kPower.find(move.id);
        power = it == kPower.end() ? 60 : it->second;
    }
    if (move.id == "weatherball" && !ctx.weather.empty()){
        power = 100;
        if (ctx.weather == "sun") type = "Fire";
        else if (ctx.weather == "rain") type = "Water";
        else if (ctx.weather == "sand") type = "Rock";
        else if (ctx.weather == "snow") type = "Ice";
    }

    const double effectiveness = dex.effectiveness(type, defender.types);
    if (effectiveness == 0) return kNone;
    if (defender.item == "airballoon" && type == "Ground") return kNone;
    if (!breaks){
        const auto absorbed = kAbsorb.find(defender.ability);
        if (absorbed != kAbsorb.end() && absorbed->second == type) return kNone;
        if (defender.ability == "soundproof" && move.sound) return kNone;
        if (defender.ability == "bulletproof" && move.bullet) return kNone;
        if (move.priority > 0 && is_one_of(defender.ability, {"dazzling", "queenlymajesty", "armortail"})) return kNone;
    }

    const bool physical = move.category == Category::Physical;
    const int attack_stat = move.off_stat >= 0 ? move.off_stat : (physical ? kAtk : kSpa);
    const int defence_stat = move.def_stat >= 0 ? move.def_stat : (physical ? kDef : kSpd);
    const Mon& attack_mon = move.off_from_target ? defender : attacker;

    int attack = boosted_stat(attack_mon, attack_stat);
    int defence = boosted_stat(defender, defence_stat);
    if (is_one_of(attacker.ability, {"hugepower", "purepower"}) && attack_stat == kAtk) attack *= 2;
    if (attacker.item == "choiceband" && attack_stat == kAtk) attack = attack * 3 / 2;
    if (attacker.item == "choicespecs" && attack_stat == kSpa) attack = attack * 3 / 2;
    if (defender.item == "assaultvest" && defence_stat == kSpd) defence = defence * 3 / 2;
    if (defender.item == "eviolite" && defender.species && defender.species->nfe) defence = defence * 3 / 2;
    if (ctx.weather == "sand" && defender.has_type("Rock") && defence_stat == kSpd) defence = defence * 3 / 2;
    if (ctx.weather == "snow" && defender.has_type("Ice") && defence_stat == kDef) defence = defence * 3 / 2;

    if (attacker.ability == "technician" && power <= 60) power *= 1.5;
    if (attacker.ability == "toughclaws" && move.contact) power *= 1.3;
    if (attacker.ability == "sharpness" && move.slicing) power *= 1.5;
    if (attacker.ability == "strongjaw" && move.bite) power *= 1.5;
    if (attacker.ability == "ironfist" && move.punch) power *= 1.2;
    if (attacker.ability == "dragonsmaw" && type == "Dragon") power *= 1.5;
    if (attacker.ability == "transistor" && type == "Electric") power *= 1.5;
    if (attacker.ability == "steelworker" && type == "Steel") power *= 1.5;
    if (attacker.ability == "sheerforce" && move.has_secondary) power *= 1.3;
    const auto boost_item = kTypeItems.find(attacker.item);
    if (boost_item != kTypeItems.end() && boost_item->second == type) power *= 1.2;

    if (is_grounded(attacker)){
        if ((ctx.terrain == "electric" && type == "Electric") || (ctx.terrain == "grassy" && type == "Grass") || (ctx.terrain == "psychic" && type == "Psychic")) power *= 1.3;
    }
    if (ctx.terrain == "misty" && type == "Dragon" && is_grounded(defender)) power *= 0.5;

    double base = std::floor(std::floor(std::floor(2.0 * kLevel / 5 + 2) * std::floor(power) * attack / defence) / 50) + 2;
    if (ctx.spread) base = std::floor(base * 0.75);
    if (ctx.weather == "sun") base = std::floor(base * (type == "Fire" ? 1.5 : type == "Water" ? 0.5 : 1.0));
    if (ctx.weather == "rain") base = std::floor(base * (type == "Water" ? 1.5 : type == "Fire" ? 0.5 : 1.0));

    double modifier = 1.0;
    if (attacker.has_type(type)) modifier *= attacker.ability == "adaptability" ? 2.0 : 1.5;
    modifier *= effectiveness;
    if (!breaks){
        if (effectiveness > 1 && is_one_of(defender.ability, {"filter", "solidrock", "prismarmor"})) modifier *= 0.75;
        if (effectiveness < 1 && attacker.ability == "tintedlens") modifier *= 2.0;
        if (is_one_of(defender.ability, {"multiscale", "shadowshield"}) && defender.hp >= 1.0) modifier *= 0.5;
        if (defender.ability == "thickfat" && (type == "Fire" || type == "Ice")) modifier *= 0.5;
        if (is_one_of(defender.ability, {"heatproof", "waterbubble"}) && type == "Fire") modifier *= 0.5;
        if (defender.ability == "furcoat" && physical) modifier *= 0.5;
        if (defender.ability == "icescales" && !physical) modifier *= 0.5;
        if (defender.ability == "purifyingsalt" && type == "Ghost") modifier *= 0.5;
        if (defender.ability == "fluffy") modifier *= move.contact ? 0.5 : type == "Fire" ? 2.0 : 1.0;
        if (defender.ability == "dryskin" && type == "Fire") modifier *= 1.25;
    }
    if (attacker.status == "brn" && physical && attacker.ability != "guts" && move.id != "facade") modifier *= 0.5;
    if (attacker.item == "lifeorb") modifier *= 1.3;
    if (attacker.item == "expertbelt" && effectiveness > 1) modifier *= 1.2;
    if (attacker.item == "muscleband" && physical) modifier *= 1.1;
    if (attacker.item == "wiseglasses" && !physical) modifier *= 1.1;

    const double max_hp = defender.stats[0];
    const auto at = [&](double roll){
        return std::max(1.0, std::floor(std::floor(base * roll) * modifier)) / max_hp;
    };
    Damage d;
    d.min = at(0.85);
    d.max = at(1.0);
    d.avg = (d.min + d.max) / 2;
    return d;
}

double expected_damage(const Dex& dex, const Mon& attacker, const Mon& defender, const MoveData& move, const CalcContext& ctx){
    CalcContext c = ctx;
    c.spread = move.spread();
    return calc_damage(dex, attacker, defender, move, c).avg * move_hits(move) * move_accuracy(move, attacker);
}

BestMove best_move(const Dex& dex, const Mon& attacker, const Mon& defender, const CalcContext& ctx){
    BestMove best;
    for (const std::string& id : attacker.moves){
        const MoveData* move = dex.move(id);
        if (!move || move->category == Category::Status) continue;
        const double value = expected_damage(dex, attacker, defender, *move, ctx);
        if (value > best.value) best = {move, value};
    }
    return best;
}
