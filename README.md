# Pokemon-VGC-Optimisation-Engine
C++ engine for competitive Pokémon VGC team optimisation!

<p align="center">
  <a href="LICENSE"><img alt="license" src="https://img.shields.io/badge/license-MIT-8b5cf6"></a>
  <img alt="language" src="https://img.shields.io/badge/C%2B%2B-23-6d3fd0?logo=cplusplus&logoColor=white">
  <img alt="simulation" src="https://img.shields.io/badge/simulation-Node%2022-6d3fd0?logo=nodedotjs&logoColor=white">
  <img alt="developed on" src="https://img.shields.io/badge/developed%20on-macOS-8b5cf6?logo=apple&logoColor=white">
  <img alt="status" src="https://img.shields.io/badge/status-work%20in%20progress-6d3fd0">
</p>
<p align="center">
  <img alt="build" src="https://img.shields.io/badge/build-CMake%20%7C%20Nix-8b5cf6?logo=cmake&logoColor=white">
  <img alt="tests" src="https://img.shields.io/badge/tests-GoogleTest-6d3fd0">
  <img alt="format" src="https://img.shields.io/badge/format-VGC%202026%20Reg%20M--D-8b5cf6">
  <img alt="battles" src="https://img.shields.io/badge/battles-Pok%C3%A9mon%20Showdown%20engine-6d3fd0">
  <img alt="data" src="https://img.shields.io/badge/data-Showdown%20replays-8b5cf6">
</p>


Build: cmake -S . -B build (Need to do once)


run to build: cmake --build build


## Phase 1: Data Acquisition
Scraped 8583 replays metaday and their replays!

## Phase 2: Analyses

### Scorer:
Scroing A Specific Pokemon:
![Scroing A Specific Pokemon](docs/img/scorer_result.png)

## Phase 3: Simulation
Battles run on Pokémon Showdown's own engine ([smogon/pokemon-showdown](https://github.com/smogon/pokemon-showdown), pinned in `sim/setup.sh`) as a child process. Everything that decides moves is C++ in `src/sim/`: the damage calculator, stat-point spreads, and the players.

One-time setup (needs Node 22 and git; clones and builds the engine, then dumps its data to `sim/generated/dex.json`):

    cd sim && npm run setup

Play two teams against each other (each team is a JSON array of builds, see `sim/teams/`):

    build/vgc_sim sim/teams/example_a.json sim/teams/example_b.json --games 100
    build/vgc_sim sim/teams/example_a.json sim/teams/example_a.json --games 100 --b random

Players are `smart` (expected damage, KO and Protect logic, Mega, Tailwind and Trick Room; speed-aware; switches out of bad matchups; picks its four by strength with a coverage tie-break; Fake Out only on the first turn out; `smart:danger` adds an experimental knockout-awareness that measured worse on glass-cannon teams), `classic` (the first version of the bot, no voluntary switching, kept to measure `smart` against) or `random`. To check the bot is actually better on your machine, put one team on both sides so only the player differs:

    build/vgc_sim sim/teams/example_a.json sim/teams/example_a.json --a smart --b classic --games 200

Above 50% (with the interval clear of it) means the newer bot is stronger. Seats alternate every game, and `--bring-a 0,1,2,3` fixes which four are brought.

Evolve teams nobody has played (needs `data/battles.json`, runs in the Nix shell like everything else):

    build/vgc_evolve                      # about 6 minutes: 24 teams, 8 generations
    build/vgc_evolve --population 40 --generations 15 --games 6 --seed 3

It builds a gauntlet of strong meta teams, starts from random legal teams (species picked by usage, a quarter of the picks uniformly at random), and each generation re-tests the leaders and breeds children by mutation and crossover (swap a Pokémon, build, move, item, ability or nature, always within what the data has seen on that species). The gauntlet adapts: each generation the leader (and the best team from a different family) joins it as a champion, and seed teams the population beats nine games in ten are retired (two stay as anchors), so the opposition gets harder as the teams improve. Only the 293 species in the Reg M-D roster (`data/regulation_mons.json`) are used, and every team is checked by Showdown's own format validator before it plays; refused teams are counted and dropped. The finalists play a longer round and are ranked by the low end of their win interval against the final gauntlet. Results land in `sim/generated/evolved/`: `team_N.json` (playable with `vgc_sim`), `gauntlet_N.json`, `opponents.json` (every opponent used) and `history.jsonl`, one row per team tried with its record against each opponent (by index into `opponents.json`), which is the training data for a later learned evaluator.
