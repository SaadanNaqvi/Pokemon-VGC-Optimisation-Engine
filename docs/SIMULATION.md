simulate battles using the data analysis from the analysis stage

- Create my own private showdown server to implment battles (since the online one is rate limited)
- Get teams from the analysis phase and test them
- Get even more simulated teams together and builds that havent been tried yet and get a final resulting team

Status: the engine is Showdown running as a child process, driven by `build/vgc_sim` (C++). The smart player beats a random player in a mirror match about 94% to 99% of the time.
Next: feed simulated win rates back into the scorer, then search builds and stat-point spreads that were never played.
