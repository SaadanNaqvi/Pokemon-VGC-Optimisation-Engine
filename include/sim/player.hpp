#pragma once

#include <cstdint>
#include <random>
#include <string>
#include <vector>

#include "sim/protocol.hpp"

// Something that plays one side of a battle. It sees the public log and answers each request
// with a choice string such as "team 1234", "move 1 1, move 2 -2 mega" or "switch 3".
class Player{
    public:
        virtual ~Player() = default;

        // The next game of a Bo3 is about to start against the same opponent
        virtual void new_game(){}

        virtual void observe(const std::vector<std::string>& lines){ (void)lines; }

        [[nodiscard]]
        virtual std::string choose(const Request& request) = 0;
};

// Picks legal moves, targets and switches at random; never Mega Evolves.
class RandomPlayer : public Player{
    public:
        explicit RandomPlayer(std::uint64_t seed) : rng_(seed){}

        [[nodiscard]]
        std::string choose(const Request& request) override;

    private:
        int pick(int count);

        std::mt19937_64 rng_;
};
