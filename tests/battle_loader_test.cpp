#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

#include "common/battle_loader.hpp"

class BattleLoader : public ::testing::Test{
    protected:
        void SetUp() override{
            dir_ = std::filesystem::temp_directory_path() / "vgc_loader_test";
            std::filesystem::create_directories(dir_);
        }

        void TearDown() override{
            std::filesystem::remove_all(dir_);
        }

        std::string write(const std::string& name, const std::string& content){
            const auto path = dir_ / name;
            std::ofstream(path) << content;
            return path.string();
        }

        std::filesystem::path dir_;
};

TEST_F(BattleLoader, MissingFileIsIoError){
    const auto r = load_battles((dir_ / "nope.json").string());
    ASSERT_FALSE(r);
    EXPECT_EQ(r.error().code, ErrorCode::Io);
}

TEST_F(BattleLoader, NotAnArrayIsFormatError){
    const auto r = load_battles(write("obj.json", "{}"));
    ASSERT_FALSE(r);
    EXPECT_EQ(r.error().code, ErrorCode::Format);
}

TEST_F(BattleLoader, InvalidJsonIsFormatError){
    const auto r = load_battles(write("bad.json", "[{"));
    ASSERT_FALSE(r);
    EXPECT_EQ(r.error().code, ErrorCode::Format);
}

TEST_F(BattleLoader, WrongTypedFieldIsFormatErrorNotACrash){
    const auto r = load_battles(write("types.json", R"([{"turns": "abc"}])"));
    ASSERT_FALSE(r);
    EXPECT_EQ(r.error().code, ErrorCode::Format);
}

TEST_F(BattleLoader, EmptyArrayIsFine){
    const auto r = load_battles(write("empty.json", "[]"));
    ASSERT_TRUE(r);
    EXPECT_TRUE(r->empty());
}

TEST_F(BattleLoader, ReadsAFullBattle){
    const auto r = load_battles(write("one.json", R"([{
        "id": "x", "format": "f", "game": 2, "series": "s-1", "turns": 3, "winner": "Ash",
        "players": {"p1": {"name": "Ash", "rating": 1500}, "p2": {"name": "Gary", "rating": null}},
        "team_sheets": {"p1": true, "p2": false},
        "teams": {"p1": [{"species": "Garchomp", "moves": ["Earthquake"], "brought": true, "lead": true}], "p2": []},
        "events": [{"turn": 1, "player": "p1", "pokemon": "Garchomp", "event": "move", "move": "Earthquake", "target": "Rotom"}]
    }])"));
    ASSERT_TRUE(r);
    ASSERT_EQ(r->size(), 1u);

    const BattleEntry& b = (*r)[0];
    EXPECT_EQ(b.id, "x");
    EXPECT_EQ(b.game_number, 2);
    EXPECT_EQ(b.series_id, "s-1");
    EXPECT_EQ(b.turns, 3);
    EXPECT_EQ(b.winner, "Ash");
    EXPECT_EQ(b.player1, "Ash");
    EXPECT_EQ(b.rating1, 1500);
    EXPECT_EQ(b.rating2, 0);
    EXPECT_TRUE(b.sheet1);
    EXPECT_FALSE(b.sheet2);
    ASSERT_EQ(b.team1.size(), 1u);
    EXPECT_EQ(b.team1[0].name(), "Garchomp");
    EXPECT_TRUE(b.team1[0].has_move("earthquake"));
    EXPECT_TRUE(b.team1[0].brought());
    EXPECT_TRUE(b.team1[0].lead());
    EXPECT_TRUE(b.team2.empty());
    ASSERT_EQ(b.events.size(), 1u);
    EXPECT_EQ(b.events[0].target, "Rotom");
}

TEST_F(BattleLoader, OlderFilesWithoutASeriesStillLoad){
    const auto r = load_battles(write("old.json", R"([{"id": "x", "game": 1}])"));
    ASSERT_TRUE(r);
    EXPECT_TRUE((*r)[0].series_id.empty());
}
