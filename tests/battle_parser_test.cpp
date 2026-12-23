#include <gtest/gtest.h>

#include <algorithm>
#include <fstream>
#include <sstream>

#include "common/battle_parser.hpp"
#include "common/battle_text.hpp"
#include "common/util.hpp"

namespace{
    std::string read_fixture(const std::string& name){
        std::ifstream in(std::string(VGC_FIXTURE_DIR) + "/" + name);
        std::stringstream buf;
        buf << in.rdbuf();
        return buf.str();
    }

    BattleEntry parse_fixture(const std::string& name){
        const std::string raw = read_fixture(name);
        EXPECT_FALSE(raw.empty()) << "missing fixture " << name;
        auto r = parse_battle(raw);
        EXPECT_TRUE(r) << (r ? "" : r.error().message);
        return r ? std::move(*r) : BattleEntry{};
    }

    BattleEntry parse_log(const std::string& log){
        auto r = parse_battle_log(log);
        EXPECT_TRUE(r) << (r ? "" : r.error().message);
        return r ? std::move(*r) : BattleEntry{};
    }

    std::vector<std::string> species_where(const Team& team, bool (Pokemon::*flag)() const){
        std::vector<std::string> out;
        for (const auto& p : team){
            if ((p.*flag)()) out.push_back(p.name());
        }
        return out;
    }

    using Names = std::vector<std::string>;

    const std::string kPreview =
        "|player|p1|Ash|1|1500\n"
        "|player|p2|Gary|2|1400\n"
        "|poke|p1|Garchomp, L50, M|\n"
        "|poke|p1|Sneasler, L50, F|\n"
        "|poke|p2|Rotom, L50|\n"
        "|poke|p2|Whimsicott, L50, M|\n";

    const std::string kOpening =
        "|switch|p1a: Chompy|Garchomp, L50, M|100/100\n"
        "|switch|p2a: Rotom|Rotom-Wash, L50|100/100\n";
}

TEST(RealReplay, Bo3WithOpenTeamSheets){
    const BattleEntry b = parse_fixture("bo3_with_sheets.json");

    EXPECT_EQ(b.id, "gen9championsvgc2026regmdbo3-2732745572");
    EXPECT_EQ(b.format, "[Gen 9 Champions] VGC 2026 Reg M-D (Bo3)");
    EXPECT_EQ(b.game_number, 1);
    EXPECT_EQ(b.series_id, "game-bestof3-gen9championsvgc2026regmdbo3-2732745571");
    EXPECT_EQ(b.turns, 4);
    EXPECT_EQ(b.winner, "jakonite_");
    EXPECT_EQ(b.player1, "Mcohen1702");
    EXPECT_EQ(b.rating1, 1136);
    EXPECT_EQ(b.player2, "jakonite_");
    EXPECT_EQ(b.rating2, 1404);
    EXPECT_TRUE(b.sheet1);
    EXPECT_TRUE(b.sheet2);
    ASSERT_EQ(b.team1.size(), 6u);
    ASSERT_EQ(b.team2.size(), 6u);

    const Pokemon& first = b.team1[0];
    EXPECT_EQ(first.name(), "Regieleki");
    EXPECT_EQ(first.item(), "Magnet");
    EXPECT_EQ(first.ability(), "Transistor");
    EXPECT_EQ(first.nature(), "Modest");
    EXPECT_EQ(first.moves(), (Names{"Protect", "Electroweb", "Thunderbolt", "VoltSwitch"}));
    EXPECT_EQ(b.team1[1].gender(), "F");
}

TEST(RealReplay, Bo3BroughtAndLeadFollowTheLog){
    const BattleEntry b = parse_fixture("bo3_with_sheets.json");

    EXPECT_EQ(species_where(b.team1, &Pokemon::brought), (Names{"Regieleki", "Delphox", "Tinkaton", "Sneasler"}));
    EXPECT_EQ(species_where(b.team1, &Pokemon::lead), (Names{"Regieleki", "Delphox"}));
    EXPECT_EQ(species_where(b.team2, &Pokemon::brought), (Names{"Metagross", "Regidrago", "Indeedee-F", "Whimsicott"}));
    EXPECT_EQ(species_where(b.team2, &Pokemon::lead), (Names{"Regidrago", "Whimsicott"}));
}

TEST(RealReplay, Bo3Events){
    const BattleEntry b = parse_fixture("bo3_with_sheets.json");

    ASSERT_EQ(b.events.size(), 26u);
    EXPECT_EQ(b.events.front().event, "switch");
    EXPECT_EQ(b.events.front().player, "p1");
    EXPECT_EQ(b.events.front().pokemon, "Regieleki");
    EXPECT_EQ(b.events.front().turn, 0);

    // the nickname "Sneezes" is reported as the species it is on the sheet
    EXPECT_TRUE(std::none_of(b.events.begin(), b.events.end(), [](const BattleEvent& e){ return e.pokemon == "Sneezes"; }));
    EXPECT_TRUE(std::any_of(b.events.begin(), b.events.end(), [](const BattleEvent& e){
        return e.event == "switch" && e.player == "p1" && e.pokemon == "Sneasler";
    }));

    const auto dragon_energy = std::find_if(b.events.begin(), b.events.end(), [](const BattleEvent& e){ return e.move == "Dragon Energy"; });
    ASSERT_NE(dragon_energy, b.events.end());
    EXPECT_EQ(dragon_energy->player, "p2");
    EXPECT_EQ(dragon_energy->pokemon, "Regidrago");
    EXPECT_EQ(dragon_energy->target, "Regieleki");
    EXPECT_EQ(dragon_energy->turn, 1);

    std::vector<std::pair<std::string, std::string>> megas;
    for (const auto& e : b.events){
        if (e.event == "mega") megas.emplace_back(e.player, e.pokemon);
    }
    EXPECT_EQ(megas, (std::vector<std::pair<std::string, std::string>>{{"p1", "Delphox"}, {"p2", "Metagross"}}));
}

TEST(RealReplay, LadderWithoutSheetsUsesTeamPreview){
    const BattleEntry b = parse_fixture("ladder_no_sheets.json");

    EXPECT_EQ(b.id, "gen9championsvgc2026regmd-2732756521");
    EXPECT_EQ(b.format, "[Gen 9 Champions] VGC 2026 Reg M-D");
    EXPECT_EQ(b.game_number, 0);
    EXPECT_TRUE(b.series_id.empty());
    EXPECT_EQ(b.turns, 4);
    EXPECT_EQ(b.winner, "rnady-bot");
    EXPECT_EQ(b.rating1, 1647);
    EXPECT_EQ(b.rating2, 1571);
    EXPECT_FALSE(b.sheet1);
    EXPECT_FALSE(b.sheet2);

    ASSERT_EQ(b.team1.size(), 6u);
    ASSERT_EQ(b.team2.size(), 6u);
    EXPECT_EQ(b.team1[0].name(), "Arcanine-Hisui");
    EXPECT_FALSE(b.team1[0].has_build());

    EXPECT_EQ(species_where(b.team1, &Pokemon::brought), (Names{"Arcanine-Hisui", "Raichu", "Staraptor", "Gholdengo"}));
    EXPECT_EQ(species_where(b.team1, &Pokemon::lead), (Names{"Staraptor", "Gholdengo"}));
    EXPECT_EQ(species_where(b.team2, &Pokemon::brought), (Names{"Raichu", "Staraptor", "Heatran", "Latios"}));
    EXPECT_EQ(species_where(b.team2, &Pokemon::lead), (Names{"Raichu", "Latios"}));
    EXPECT_EQ(b.events.size(), 29u);
}

TEST(RealReplay, SameSpeciesOnBothSidesStaysSeparate){
    const BattleEntry b = parse_fixture("ladder_no_sheets.json");

    std::vector<std::pair<std::string, int>> megas;
    for (const auto& e : b.events){
        if (e.event == "mega") megas.emplace_back(e.player + ":" + e.pokemon, e.turn);
    }
    EXPECT_EQ(megas, (std::vector<std::pair<std::string, int>>{{"p2:Raichu", 1}, {"p1:Raichu", 2}}));
}

TEST(ParseBattleLog, EmptyLogIsFormatError){
    const auto r = parse_battle_log("");
    ASSERT_FALSE(r);
    EXPECT_EQ(r.error().code, ErrorCode::Format);
}

TEST(ParseBattleLog, GarbageLinesAreIgnored){
    const auto r = parse_battle_log("hello\n|\n||\n|switch\n|move|\n|faint|x\n");
    ASSERT_FALSE(r);
    EXPECT_EQ(r.error().code, ErrorCode::Format);
}

TEST(ParseBattleLog, CopiesIdAndFormat){
    const auto r = parse_battle_log(kPreview + "|turn|1\n" + kOpening, "sim-1", "gen9test");
    ASSERT_TRUE(r);
    EXPECT_EQ(r->id, "sim-1");
    EXPECT_EQ(r->format, "gen9test");
}

TEST(ParseBattleLog, ReadsPlayersAndRatings){
    const BattleEntry b = parse_log(kPreview + kOpening);
    EXPECT_EQ(b.player1, "Ash");
    EXPECT_EQ(b.rating1, 1500);
    EXPECT_EQ(b.player2, "Gary");
    EXPECT_EQ(b.rating2, 1400);
}

TEST(ParseBattleLog, BlankPlayerLineDoesNotEraseTheName){
    const BattleEntry b = parse_log(kPreview + kOpening + "|player|p1|\n");
    EXPECT_EQ(b.player1, "Ash");
}

TEST(ParseBattleLog, UnratedPlayerHasZeroRating){
    const BattleEntry b = parse_log("|player|p1|Ash|1|\n|player|p2|Gary|2\n" + kPreview.substr(kPreview.find("|poke")) + kOpening);
    EXPECT_EQ(b.rating1, 0);
    EXPECT_EQ(b.rating2, 0);
}

TEST(ParseBattleLog, TurnsIsTheHighestTurnSeen){
    const BattleEntry b = parse_log(kPreview + kOpening + "|turn|1\n|turn|2\n|turn|5\n|win|Ash\n");
    EXPECT_EQ(b.turns, 5);
    EXPECT_EQ(b.winner, "Ash");
}

TEST(ParseBattleLog, GameNumberComesFromTheBestOfBanner){
    const BattleEntry b = parse_log("|uhtml|bestof|<h2><strong>Game 2</strong> of <a href=\"/x\">a best-of-3</a></h2>\n" + kPreview + kOpening);
    EXPECT_EQ(b.game_number, 2);
}

TEST(ParseBattleLog, SeriesIdComesFromTheBestOfLink){
    const BattleEntry b = parse_log("|uhtml|bestof|<h2><strong>Game 3</strong> of <a href=\"/game-bestof3-fmt-77\">a best-of-3</a></h2>\n" + kPreview + kOpening);
    EXPECT_EQ(b.game_number, 3);
    EXPECT_EQ(b.series_id, "game-bestof3-fmt-77");
}

TEST(ParseBattleLog, BannerWithoutALinkLeavesTheSeriesEmpty){
    const BattleEntry b = parse_log("|uhtml|bestof|<h2><strong>Game 2</strong> of 3</h2>\n" + kPreview + kOpening);
    EXPECT_EQ(b.game_number, 2);
    EXPECT_TRUE(b.series_id.empty());
}

TEST(ParseBattleLog, OnlyOpeningSwitchesAreLeads){
    const BattleEntry b = parse_log(kPreview + kOpening + "|turn|1\n|switch|p1b: Sneezes|Sneasler, L50, F|100/100\n");
    EXPECT_EQ(species_where(b.team1, &Pokemon::brought), (Names{"Garchomp", "Sneasler"}));
    EXPECT_EQ(species_where(b.team1, &Pokemon::lead), (Names{"Garchomp"}));
}

TEST(ParseBattleLog, FormeMatchesTheBaseSpeciesOnTheTeam){
    const BattleEntry b = parse_log(kPreview + kOpening + "|turn|1\n|move|p2a: Rotom|Hydro Pump|p1a: Chompy\n");
    EXPECT_EQ(species_where(b.team2, &Pokemon::brought), (Names{"Rotom"}));
    ASSERT_EQ(b.events.size(), 3u);
    EXPECT_EQ(b.events[1].pokemon, "Rotom");
    EXPECT_EQ(b.events[2].pokemon, "Rotom");
    EXPECT_EQ(b.events[2].target, "Garchomp");
}

TEST(ParseBattleLog, NicknamesResolveToSpecies){
    const BattleEntry b = parse_log(kPreview + kOpening + "|turn|1\n|move|p1a: Chompy|Earthquake|p2a: Rotom\n|faint|p1a: Chompy\n");
    ASSERT_EQ(b.events.size(), 4u);
    EXPECT_EQ(b.events[2].event, "move");
    EXPECT_EQ(b.events[2].pokemon, "Garchomp");
    EXPECT_EQ(b.events[2].move, "Earthquake");
    EXPECT_EQ(b.events[2].turn, 1);
    EXPECT_EQ(b.events[3].event, "faint");
    EXPECT_EQ(b.events[3].pokemon, "Garchomp");
}

TEST(ParseBattleLog, MovesTriggeredByAnotherEffectAreSkipped){
    const BattleEntry b = parse_log(kPreview + kOpening +
        "|turn|1\n|move|p2a: Rotom|Dance|p1a: Chompy|[from]ability: Dancer\n|move|p1a: Chompy|Protect|p1a: Chompy\n");
    ASSERT_EQ(b.events.size(), 3u);
    EXPECT_EQ(b.events[2].move, "Protect");
}

TEST(ParseBattleLog, MegaEventIsRecorded){
    const BattleEntry b = parse_log(kPreview + kOpening + "|turn|1\n|-mega|p1a: Chompy|Garchomp|Garchompite\n");
    ASSERT_EQ(b.events.size(), 3u);
    EXPECT_EQ(b.events[2].event, "mega");
    EXPECT_EQ(b.events[2].player, "p1");
    EXPECT_EQ(b.events[2].pokemon, "Garchomp");
}

TEST(ParseBattleLog, UnknownSidesAreIgnored){
    const BattleEntry b = parse_log(kPreview + kOpening + "|switch|p3a: X|Garchomp, L50|100/100\n|faint|p3a: X\n");
    EXPECT_EQ(b.events.size(), 3u);
}

TEST(ParseBattleLog, ShortIdentsAreIgnored){
    const BattleEntry b = parse_log(kPreview + kOpening + "|move|p1|Earthquake|p2\n|faint|x\n");
    EXPECT_EQ(b.events.size(), 2u);
}

TEST(ParseBattleLog, ShowteamBeatsPreviewAndMarksTheSheet){
    const BattleEntry b = parse_log(
        "|poke|p1|Garchomp, L50, M|\n|poke|p2|Rotom, L50|\n"
        "|showteam|p1|Chompy|Garchomp|LifeOrb|RoughSkin|Earthquake,Protect|Jolly||M|||50\n"
        "|switch|p1a: Chompy|Garchomp, L50, M|100/100\n"
        "|switch|p2a: Rotom|Rotom, L50|100/100\n");
    EXPECT_TRUE(b.sheet1);
    EXPECT_FALSE(b.sheet2);
    ASSERT_EQ(b.team1.size(), 1u);
    EXPECT_EQ(b.team1[0].item(), "LifeOrb");
    EXPECT_EQ(b.team1[0].moves(), (Names{"Earthquake", "Protect"}));
    ASSERT_EQ(b.team2.size(), 1u);
    EXPECT_FALSE(b.team2[0].has_build());
}

TEST(ParseBattleLog, NoSwitchMeansNoTeamsEvenWithPreview){
    const auto r = parse_battle_log(kPreview);
    ASSERT_FALSE(r);
    EXPECT_EQ(r.error().code, ErrorCode::Format);
}

TEST(ParseBattle, InvalidJsonIsParseError){
    const auto r = parse_battle("{nope");
    ASSERT_FALSE(r);
    EXPECT_EQ(r.error().code, ErrorCode::Parse);
}

TEST(ParseBattle, MissingOrWrongTypedLogIsFormatError){
    for (const char* raw : {R"({"id": "x"})", R"({"log": 5})", "[]", "5"}){
        const auto r = parse_battle(raw);
        ASSERT_FALSE(r) << raw;
        EXPECT_EQ(r.error().code, ErrorCode::Format) << raw;
    }
}

TEST(ParseBattle, WrongTypedIdAndFormatAreTolerated){
    const std::string log = kPreview + kOpening;
    ojson j = {{"id", 5}, {"format", nullptr}, {"log", log}};
    const auto r = parse_battle(j.dump());
    ASSERT_TRUE(r);
    EXPECT_EQ(r->id, "");
    EXPECT_EQ(r->format, "");
}

TEST(ParseBattle, SameInputGivesSameOutput){
    const std::string raw = read_fixture("bo3_with_sheets.json");
    const auto a = parse_battle(raw);
    const auto b = parse_battle(raw);
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    EXPECT_EQ(a->events.size(), b->events.size());
    EXPECT_EQ(a->team1[0].name(), b->team1[0].name());
}
