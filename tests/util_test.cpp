#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>

#include "common/util.hpp"

using Strings = std::vector<std::string>;

TEST(Split, BasicTokens){
    EXPECT_EQ(split("a|b|c", '|'), (Strings{"a", "b", "c"}));
    EXPECT_EQ(split("abc", '|'), (Strings{"abc"}));
}

TEST(Split, EmptyInputHasNoTokens){
    EXPECT_TRUE(split("", '|').empty());
}

TEST(Split, KeepsEmptyTokensInTheMiddleAndFront){
    EXPECT_EQ(split("a||b", '|'), (Strings{"a", "", "b"}));
    EXPECT_EQ(split("|a", '|'), (Strings{"", "a"}));
    EXPECT_EQ(split("|", '|'), (Strings{""}));
}

TEST(Split, DropsTrailingEmptyToken){
    EXPECT_EQ(split("a|", '|'), (Strings{"a"}));
}

TEST(DumpLines, OneElementPerLineWithCommas){
    EXPECT_EQ(dump_lines(ojson::array({1, 2}), 2), "  1,\n  2\n");
    EXPECT_EQ(dump_lines(ojson::array(), 2), "");
}

class WriteJsonLines : public ::testing::Test{
    protected:
        void SetUp() override{
            dir_ = std::filesystem::temp_directory_path() / "vgc_util_test";
            std::filesystem::create_directories(dir_);
        }

        void TearDown() override{
            std::filesystem::remove_all(dir_);
        }

        std::filesystem::path dir_;
};

TEST_F(WriteJsonLines, WritesFormattedArray){
    const auto path = (dir_ / "out.json").string();
    ASSERT_TRUE(write_json_lines(path, ojson::array({1, 2})));

    std::ifstream in(path);
    std::stringstream buf;
    buf << in.rdbuf();
    EXPECT_EQ(buf.str(), "[\n  1,\n  2\n]\n");
}

TEST_F(WriteJsonLines, UnwritablePathIsIoError){
    const auto r = write_json_lines((dir_ / "missing" / "out.json").string(), ojson::array());
    ASSERT_FALSE(r);
    EXPECT_EQ(r.error().code, ErrorCode::Io);
    EXPECT_NE(r.error().message.find("missing"), std::string::npos);
}

TEST(ToId, LowercasesAndDropsPunctuation){
    EXPECT_EQ(to_id("Mr. Mime-Galar"), "mrmimegalar");
    EXPECT_EQ(to_id("Fake Out"), "fakeout");
    EXPECT_EQ(to_id("FakeOut"), "fakeout");
    EXPECT_EQ(to_id(""), "");
}

TEST(JsonOr, ReturnsValueOrFallback){
    const ojson j = {{"a", 5}, {"b", nullptr}, {"c", "x"}};
    EXPECT_EQ(json_or<int>(j, "a", 0), 5);
    EXPECT_EQ(json_or<int>(j, "b", 7), 7);
    EXPECT_EQ(json_or<int>(j, "missing", 9), 9);
    EXPECT_EQ(json_or<std::string>(ojson::array(), "a", "none"), "none");
}

TEST(JsonOr, WrongTypeThrows){
    const ojson j = {{"c", "x"}};
    EXPECT_THROW(json_or<int>(j, "c", 0), ojson::exception);
}
