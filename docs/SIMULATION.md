simulate battles using the data analysis from the analysis stage

- Create my own private showdown server to implment battles (since the online one is rate limited)
- Get teams from the analysis phase and test them
- Get even more simulated teams together and builds that havent been tried yet and get a final resulting team

Status: the engine is Showdown running as a child process, driven by `build/vgc_sim` (C++). The smart player beats a random player in a mirror match about 94% to 99% of the time.
`build/vgc_evolve` runs the evolutionary search: random legal teams, tested against a gauntlet of meta teams in the simulator, bred by mutation and crossover, with every team tried logged to `sim/generated/evolved/history.jsonl`.
Next: evolve stat-point spreads too (they come from a heuristic now), train a small network on `history.jsonl` to score teams without battles, and use it to guide the search. A stronger bot (voluntary switching) comes before trusting any of the results.
