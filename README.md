# Pokemon VGC Optimisation Engine

A C++ tool that looks for a strong team in Pokémon Champions VGC (Regulation M-D, Bo3). It scrapes Showdown replays, works out what the meta looks like, then plays thousands of battles on Showdown's own engine to find teams nobody has played yet.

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

## The team I'm playing

One of the top three teams from the latest evolutionary search, run against real teams from replays with every match a best of three. It is in [sim/teams/final.json](sim/teams/final.json), so you can play it with `vgc_sim`.

| Pokémon | Item | Ability | Nature | Moves | Stat points (HP/Atk/Def/SpA/SpD/Spe) |
|---|---|---|---|---|---|
| Basculegion | Sitrus Berry | Adaptability | Adamant | Wave Crash, Last Respects, Aqua Jet, Protect | 2 / 32 / 0 / 0 / 0 / 32 |
| Kingambit | Black Glasses | Defiant | Adamant | Kowtow Cleave, Iron Head, Sucker Punch, Protect | 2 / 32 / 0 / 0 / 0 / 32 |
| Indeedee-F | Rocky Helmet | Psychic Surge | Relaxed | Follow Me, Helping Hand, Psychic, Trick Room | 32 / 0 / 32 / 2 / 0 / 0 |
| Raichu | Raichunite Y | Static | Timid | Fake Out, Zap Cannon, Focus Blast, Protect | 2 / 0 / 0 / 32 / 0 / 32 |
| Regidrago | Choice Scarf | Dragon's Maw | Timid | Dragon Energy, Draco Meteor, Dragon Pulse, Earth Power | 2 / 0 / 0 / 32 / 0 / 32 |
| Glimmora | Glimmoranite | Toxic Debris | Timid | Power Gem, Sludge Bomb, Earth Power, Spiky Shield | 2 / 0 / 0 / 32 / 0 / 32 |

Two Pokémon hold Mega Stones; only one can Mega Evolve in a battle. The stat points follow a simple rule (offensive builds max their attack stat and Speed, bulky builds max HP and a defence), so they are a starting point and not a tuned result.

**How it did.** It won 71.5% of 480 Bo3 series against the final set of 16 opponent teams (95% interval 67.3% to 75.3%). The same six with Raichunite X scored 74.6%, with an overlapping interval. I chose Y because the Raichu attacks specially and No Guard makes Zap Cannon and Focus Blast always hit.

**Where it loses.** Over the run it won only 20% of series against a Registeel, Kingambit, Dragapult, Golisopod, Tyranitar, Regidrago team, and 27% against Basculegion, Chandelure, Floette-Eternal, Kingambit, Salamence, Sneasler.

**The bring matters more than the six.** Against my earlier team ([sim/teams/previous.json](sim/teams/previous.json)), with the bot choosing its own four, this team won only 2 of 100 Bo3 series. With the four and leads found by `--pick` (for example Basculegion and Kingambit leading, Regidrago and Glimmora in the back) it won all 10 series it was tested on. The bot's team preview is the weak point.

These numbers say how the team does against this simulator's bot, not against people. See [What this doesn't tell you](#what-this-doesnt-tell-you).

**On the real ladder.** I played Showdown's Reg M-D Bo3 ladder with it, trying to reach the top 500. My rating peaked at 1359 when number 500 was on 1366, so I got within seven points, then slid back to finish on 1241. My overall record was 64 wins and 62 losses, which includes matches with earlier teams. That is far below the 71.5% it scored against the bot.

## How it works

1. **Data.** `data_acq` pulls the Reg M-D roster and Showdown's public replays, and parses them into one `battles.json`.
2. **Analysis.** `vgc_analysis` turns that into usage, win rates with confidence intervals, the most common sets, pair synergy, a matchup matrix, a team scorer, a beam search, and a bring-4 chooser.
3. **Simulation.** `vgc_sim` plays two teams against each other. The battles run on Showdown's real engine as a child process. Everything that picks moves (damage calculator, stat points, the players) is C++.
4. **Evolution.** `vgc_evolve` breeds teams from the sets seen in the data and tests them in the simulator, which is how the team above was found.

### Reg M-D rules the code enforces

- Bring 4 of 6. One Mega Evolution per battle, though a team can carry several stones.
- Species clause and item clause.
- Level 50, and Champions stat points: 66 in total, at most 32 in one stat.
- Only the 293 species in the regulation roster are used, and each team is checked with Showdown's own validator before it plays.

## What I found along the way

These are the problems that mattered, because they changed the results.

**A new bot that looked better and wasn't.** I added switching, speed awareness, a smarter team preview and "will I be knocked out first" logic to the player. Against the original bot on the same team it won 56.7% on one team and 3.7% on another (a team of fast, hard hitters). Switching each feature on and off one at a time showed two of them were responsible: the knockout logic (27% on its own) and the team preview (15% on its own). The knockout logic is now off by default, and the preview ranks by strength like the old one. The shipped bot ties the original on both teams (52.0% and 48.3%, intervals around 50%). It is not better in that test, only not worse.

**A fixed set of opponents stops teaching anything.** With the same six opponents the population averaged about 90% by generation 3, so the search couldn't tell a good team from a great one. The gauntlet now adapts: each generation the leader joins as a champion, a team from a different family joins too, and original opponents that the population beats 9 games in 10 are retired. Win rates fell to a range where they separate teams.

**Looking further ahead made the bot worse.** Playing its best choices two more turns ahead dropped it to roughly 30% to 40% against the one-turn version, because it assumed both sides would keep attacking. That was removed. It now looks one turn ahead and scores who moves first and the stat boosts afterwards, and it expects Protect, switches, Tailwind, Trick Room and setup in reply.

**Remembering game one helps a little.** In a Bo3 the bot now remembers what the opponent brought, led, Protected with and switched. It won 53% to 59% of series against itself without that memory, and 78% against the bot with no look-ahead. The planning additions on their own were worth about 54%, close to noise.

**Per-run win rates can't be compared across runs.** Seed 1 reported 96% against its own gauntlet. In the round-robin its teams scored 27% and 25%, because that gauntlet was made of teams it had evolved itself. Only the round-robin is a fair comparison.

**Team strength is not transitive.** One finalist beat a second 100 games to 0 and lost to a third 0 to 100. With results this lopsided, "the best team" depends on which opponents you test against, so the pick is the team without a hard counter, not the one with the top average.

## What this doesn't tell you

- The bot knows the opponent's exact team and sets and only looks one turn ahead. Teams that win here may rely on things a person would play around.
- Stat points come from a fixed rule and are not searched.
- The rules come from fan guides and the Showdown format. I didn't check them against an official source.
- The data comes from public ladder replays. Only replays with open team sheets give exact sets, and that is a minority of the games.

## Getting started

You need [Nix](https://nixos.org/download) with flakes and `git`. The Nix shell provides the compiler, CMake, Node 22, cpr, nlohmann_json and GoogleTest. Run the commands below inside it.

```
git clone https://github.com/SaadanNaqvi/Pokemon-VGC-Optimisation-Engine
cd Pokemon-VGC-Optimisation-Engine
nix develop
cmake -S . -B build
cmake --build build -j
cd sim && npm run setup && cd ..
ctest --test-dir build
```

`npm run setup` clones Showdown at a pinned commit into `sim/vendor/`, builds it, and dumps its data to `sim/generated/dex.json`. It needs internet and takes a few minutes. Showdown's npm package is too old for Champions, which is why it is cloned.

### Get the data

`data/` is not in the repo, so every fresh clone has to build it:

```
build/data_acq regulation                           # the legal roster
build/data_acq showdown --limit 15000 --threads 6   # newest 15k replays
build/data_acq parse                                # builds data/battles.json
```

Searching and downloading is slow and Showdown rate limits it, so start with `--limit`. Downloads can be interrupted and resumed. `--min-rating R` skips lower-rated games, and leaving `--limit` out downloads everything the search finds. `build/data_acq all` runs all three steps with no limit.

Check it worked:

```
build/vgc_analysis usage | head
```

### Look at the meta

```
build/vgc_analysis usage                  # team / brought / lead / Mega rate / win rate per Pokémon
build/vgc_analysis matchups               # who beats who
build/vgc_analysis sets Sneasler          # the most common builds of one Pokémon
build/vgc_analysis pairs                  # which pairs do better together than apart
build/vgc_analysis score Sneasler Kingambit Rillaboom
build/vgc_analysis search Sneasler        # best team the scorer can build around Sneasler
build/vgc_analysis bring <your 6> vs <their 6>   # from ladder history; vgc_bring below uses the calculator and the simulator
```

![Scoring a specific Pokémon](docs/img/scorer_result.png)

### Play two teams against each other

A team is a JSON array of builds. See [sim/teams/](sim/teams/) for examples.

```
build/vgc_sim sim/teams/final.json sim/teams/example_a.json --games 200
```

Options: `--a` and `--b` pick the player (`smart`, `classic` or `random`), `--bring-a 0,1,2,3` fixes which four are brought, `--threads N`, `--seed N`, and `--no-validate` skips the legality check. Seats swap every game, and the output gives a 95% Wilson interval.

`classic` is the first version of the bot, kept so the newer one has something to be measured against. To test the bot yourself, put one team on both sides so only the player differs:

```
build/vgc_sim sim/teams/example_a.json sim/teams/example_a.json --a smart --b classic --games 300
```

### Pick your four against a team

Copy the opponent's team from Showdown (Export, or the open team sheet) and pipe it in. Your own team is read from `sim/teams/final.json`:

```
pbpaste | build/vgc_bring                  # macOS; on Linux use xclip -o or wl-paste
build/vgc_bring --theirs enemy.txt         # or save the paste to a file
build/vgc_bring --theirs enemy.txt --quick      # about 200 battles, 20-30 seconds
build/vgc_bring --theirs enemy.txt --games 40   # all 15 fours, then the lead pairs
```

Without `--games` it uses the damage calculator only, so it answers instantly: your best answer to each of their Pokémon, and all 15 ways to pick four ranked. With `--games N` every choice of four, and then every lead pair of the best four, is played N games against their team in the simulator (about 600 games at 40, a minute or two). `--quick` plays only the 4 best fours by calculator score, 20 games each, for when time is short. Use 60 or more games if the top choices are close. `--mine FILE` uses a different team of yours.

The calculator ignores things like Intimidate, Trick Room, Fake Out and Thunder Wave. The simulated games include them, so trust `--games` over the calculator when they disagree.

### Pick four and leads by simulation

```
build/vgc_sim sim/teams/final.json sim/teams/verdecul.json --pick --bo3
```

This plays every four and lead pair against that team and lists the best five.

### Search for teams

Run this inside `nix develop`:

```
build/vgc_evolve --gauntlet 12 --population 32 --opponent sim/teams/verdecul.json
```

The 12 opponents are real teams from replays with shared sheets, and `--opponent FILE` adds a team you lost to (Showdown paste or JSON, repeatable). Matches are best of three; `--bo1` is faster. `--synthetic` goes back to opponents built from usage data. The run behind the team above took about 65 minutes and played about 16,000 series.

The output folder (`sim/generated/evolved`, or `--out DIR`) gets `team_1.json` to `team_5.json` (best first), the opponents it used, and `history.jsonl`, one row per team tried with its record against each opponent.

The search is random, so it is worth running several seeds and comparing the winners with the round-robin script:

```
scripts/pick_team.sh 100 2 sim/generated/evolved_s1 sim/generated/evolved_s2 sim/generated/evolved_s3
```

It plays the top teams of each run against each other and prints each team's average win rate and its worst matchup.

## Repository layout

```
src/common, include/common    shared types, battle parser, JSON helpers
src/data_acq                  roster and replay scrapers, replay parser
src/analysis                  usage, sets, pairs, scorer, search, bring selection
src/sim                       dex, damage calc, stat points, players, engine process, evolve, bring tool
sim/                          Showdown setup script, example teams, final team
scripts/pick_team.sh          round-robin between teams from several runs
docs/                         planning notes
tests/                        about 240 GoogleTest tests
```

## Tests

```
ctest --test-dir build
```

The tests that start the Showdown engine skip themselves if it isn't installed.

## Not done yet

- A stronger bot: it doesn't plan more than one turn ahead.
- Searching stat-point spreads instead of using the rule.
- Training a small model on `history.jsonl` to score teams without battles. The data format is already there.

## License

MIT, see [LICENSE](LICENSE).
