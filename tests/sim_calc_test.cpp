#include <nlohmann/json.hpp>

#include "sim_support.hpp"

namespace{
    const MoveData& move_of(const Dex& dex, const char* id){
        const MoveData* m = dex.move(id);
        EXPECT_NE(m, nullptr) << id;
        static const MoveData none;
        return m ? *m : none;
    }

    Mon sneasler(const Dex& dex){
        return mon(dex, build("Sneasler", "whiteherb", "unburden", "adamant", {"closecombat", "fakeout", "gunkshot", "protect"}));
    }
}

TEST(SimCalc, StabEffectivenessAndImmunity){
    REQUIRE_DEX(dex);
    const Mon attacker = sneasler(*dex);
    const Mon rillaboom = mon(*dex, build("Rillaboom", "assaultvest", "grassysurge", "adamant", {"woodhammer"}));
    const Mon gengar = mon(*dex, build("Gengar", "leftovers", "cursedbody", "timid", {"shadowball"}));

    const Damage vs_grass = calc_damage(*dex, attacker, rillaboom, move_of(*dex, "gunkshot"));
    EXPECT_FALSE(vs_grass.immune);
    EXPECT_GT(vs_grass.min, 0);
    EXPECT_LE(vs_grass.min, vs_grass.avg);
    EXPECT_LE(vs_grass.avg, vs_grass.max);

    const Damage ghost = calc_damage(*dex, attacker, gengar, move_of(*dex, "closecombat"));
    EXPECT_TRUE(ghost.immune);
    EXPECT_EQ(ghost.avg, 0);

    EXPECT_GT(calc_damage(*dex, attacker, rillaboom, move_of(*dex, "closecombat")).avg, 0);
    EXPECT_TRUE(calc_damage(*dex, attacker, rillaboom, move_of(*dex, "protect")).immune);
}

TEST(SimCalc, SpreadMovesDoLessAndHitsMultiply){
    REQUIRE_DEX(dex);
    const Mon attacker = mon(*dex, build("Chandelure", "chandelurite", "flashfire", "modest", {"heatwave"}));
    const Mon target = sneasler(*dex);
    const MoveData& heat_wave = move_of(*dex, "heatwave");
    CalcContext single;
    CalcContext spread;
    spread.spread = true;
    const double one = calc_damage(*dex, attacker, target, heat_wave, single).avg;
    const double many = calc_damage(*dex, attacker, target, heat_wave, spread).avg;
    EXPECT_NEAR(many / one, 0.75, 0.03);
    EXPECT_GT(move_hits(move_of(*dex, "bulletseed")), 3.0);
    EXPECT_DOUBLE_EQ(move_hits(move_of(*dex, "closecombat")), 1.0);
}

TEST(SimCalc, WeatherTerrainAndBoostsChangeDamage){
    REQUIRE_DEX(dex);
    const Mon attacker = mon(*dex, build("Chandelure", "chandelurite", "flashfire", "modest", {"heatwave"}));
    const Mon target = sneasler(*dex);
    const MoveData& fire = move_of(*dex, "heatwave");
    CalcContext rain;
    rain.weather = "rain";
    CalcContext sun;
    sun.weather = "sun";
    const double neutral = calc_damage(*dex, attacker, target, fire).avg;
    EXPECT_NEAR(calc_damage(*dex, attacker, target, fire, rain).avg / neutral, 0.5, 0.03);
    EXPECT_NEAR(calc_damage(*dex, attacker, target, fire, sun).avg / neutral, 1.5, 0.03);

    Mon weakened = attacker;
    weakened.boosts[3] = -1;
    EXPECT_NEAR(calc_damage(*dex, weakened, target, fire).avg / neutral, 2.0 / 3.0, 0.03);

    const Mon psychic_user = mon(*dex, build("Indeedee-F", "rockyhelmet", "psychicsurge", "bold", {"psychic"}));
    const MoveData& psychic = move_of(*dex, "psychic");
    CalcContext terrain;
    terrain.terrain = "psychic";
    EXPECT_NEAR(calc_damage(*dex, psychic_user, target, psychic, terrain).avg / calc_damage(*dex, psychic_user, target, psychic).avg, 1.3, 0.03);
}

TEST(SimCalc, AbilitiesCanMakeAMoveHarmless){
    REQUIRE_DEX(dex);
    const Mon ground = mon(*dex, build("Garchomp", "choicescarf", "roughskin", "jolly", {"earthquake"}));
    const Mon floater = mon(*dex, build("Rotom-Wash", "leftovers", "levitate", "modest", {"hydropump"}));
    EXPECT_TRUE(calc_damage(*dex, ground, floater, move_of(*dex, "earthquake")).immune);
}

TEST(SimCalc, BestMoveAndExpectedDamage){
    REQUIRE_DEX(dex);
    const Mon attacker = sneasler(*dex);
    const Mon target = mon(*dex, build("Kingambit", "blackglasses", "defiant", "adamant", {"suckerpunch"}));
    const BestMove best = best_move(*dex, attacker, target);
    ASSERT_NE(best.move, nullptr);
    EXPECT_EQ(best.move->id, "closecombat");
    EXPECT_GT(best.value, 0.5);

    const MoveData& gunk_shot = move_of(*dex, "gunkshot");
    const double raw = calc_damage(*dex, attacker, mon(*dex, build("Rillaboom", "", "grassysurge", "adamant", {})), gunk_shot).avg;
    const double expected = expected_damage(*dex, attacker, mon(*dex, build("Rillaboom", "", "grassysurge", "adamant", {})), gunk_shot);
    EXPECT_NEAR(expected, raw * 0.8, 1e-9);
}

TEST(SimCalc, MatchesTheEnginesMinimumRoll){
    REQUIRE_DEX(dex);
    std::ifstream in(std::string(VGC_FIXTURE_DIR) + "/sim_damage.json");
    ASSERT_TRUE(in) << "missing fixture sim_damage.json";
    const ojson entries = ojson::parse(in);
    ASSERT_GT(entries.size(), 100u);

    int checked = 0;
    for (const auto& e : entries){
        Mon attacker = mon(*dex, e.at("attacker").get<Build>());
        Mon defender = mon(*dex, e.at("defender").get<Build>());
        for (const auto& [stat, stage] : e.at("attacker_boosts").items()) attacker.boosts[static_cast<size_t>(stat_index(stat))] = stage.get<int>();
        for (const auto& [stat, stage] : e.at("defender_boosts").items()) defender.boosts[static_cast<size_t>(stat_index(stat))] = stage.get<int>();

        CalcContext ctx;
        ctx.weather = e.at("weather").get<std::string>();
        ctx.terrain = e.at("terrain").get<std::string>();
        const std::string move_id = e.at("move").get<std::string>();
        const MoveData& move = move_of(*dex, move_id.c_str());
        const Damage mine = calc_damage(*dex, attacker, defender, move, ctx);
        const double engine = e.at("engine_min").get<double>();

        // The engine's raw damage function neither changes a move's type (Weather Ball) nor checks
        // ability immunities (Flash Fire); both happen later when the move is used.
        if (move.id == "weatherball") continue;
        if (mine.immune && dex->effectiveness(move.type, defender.types) > 0) continue;

        const std::string label = e.at("attacker").at("species").get<std::string>() + " " + move_id + " -> " + e.at("defender").at("species").get<std::string>();
        if (mine.immune) EXPECT_EQ(engine, 0.0) << label;
        else{
            EXPECT_GE(engine, mine.min * 0.97 - 0.003) << label;
            EXPECT_LE(engine, mine.min * 1.10 + 0.01) << label;
        }
        ++checked;
    }
    EXPECT_GT(checked, 150);
}
