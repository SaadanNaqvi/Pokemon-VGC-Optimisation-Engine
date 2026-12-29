simulate battles using the data analysis from the analysis stage

- Create my own private showdown server to implment battles (since the online one is rate limited)
- Get teams from the analysis phase and test them
- Get even more simulated teams together and builds that havent been tried yet and get a final resulting team

Status: the engine is Showdown running as a child process, driven by `build/vgc_sim` (C++). The smart player beats a random player in a mirror match about 94% to 99% of the time.
`build/vgc_evolve` runs the evolutionary search: random legal teams, tested against a gauntlet of meta teams in the simulator, bred by mutation and crossover, with every team tried logged to `sim/generated/evolved/history.jsonl`.
Next: evolve stat point spreads too (they come from a heuristic now), train a small network on `history.jsonl` to score teams without battles, and use it to guide the search. The bot now switches out of bad matchups, accounts for speed and being knocked out first, and chooses its bring and leads as a group; verify with `vgc_sim ... --a smart --b classic` before trusting evolved teams.

`vgc_evolve` now tests against real replay teams with shared sheets (`--synthetic` goes back to teams built from usage data). Add a team you lost to with `--opponent FILE` (Showdown paste or JSON, repeatable).

The bot plays our move pairs and switches out against the opponent's likely replies, and also scores who moves first and stat boosts afterwards. Their replies include Protect, switches, Tailwind, Trick Room and setup. In a Bo3 (`vgc_sim --bo3`, and by default in `vgc_evolve`; `--bo1` to turn off) it remembers their bring, leads, Protects and switches. `smart:nolook`, `noplan`, `noadapt` and `noaware` turn each off for comparison.

## What to bring

`build/vgc_sim sim/teams/final.json <opponent.json> --pick` plays every four and lead pair against the opposing team and lists the best five. Run it from the repo root. `--games N` sets games per lineup (default 20).
