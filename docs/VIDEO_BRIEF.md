# Animation brief: "I built an engine to make my Pokémon team for me"

You are making the animations for a YouTube video that explains a code project. Everything you need is in this document. Do not invent numbers, features or results beyond what is written here.

## What to deliver

- One self-contained HTML file per scene (inline CSS, SVG and JavaScript, no external assets or libraries).
- 1920×1080, autoplaying, one animation timeline per scene, ending on a held frame so I can cut cleanly. I will screen record them.
- `R` restarts a scene. No buttons, cursors or scrollbars on screen.
- Start with scene 1 only and wait for my feedback, then do the rest in the same style.

## Style

- Dark background (#0f0b1a), purple accents (#8b5cf6, #6d3fd0), near-white text, one warm colour (#f59e0b) used only for "this went wrong".
- Large text: nothing under 32px. At most about 12 words on screen outside code and tables.
- Motion explains something: data flows, filtering, counting, branching, ranking. No decorative spinning.
- Represent Pokémon as labelled cards with their type colours. Do not draw or recreate official artwork or logos.
- Keep the same visual for the same thing in every scene: a replay is a small document, a team is a row of six cards, the bot is one icon.

## The audience

People who like Pokémon or programming but may know only one of the two. Explain each term the first time: VGC (the official doubles format), bring 4 of 6, Bo3 (best of three), Mega Evolution.

## The project in one line

A C++ program that reads real replays, learns what people play, then runs thousands of battles to evolve a competitive team.

## The four systems

```
Showdown replays ─▶ 1. Data ─▶ 2. Analysis ─▶ 3. Simulation ◀─▶ 4. Evolution ─▶ a team
                                                    ▲
                                              the bot (C++)
```

## Scenes

Times are targets. Narration is what I say over the scene; do not put it all on screen.

### 1. The problem (20s)
Visual: six team cards. A Bo3 scoreboard goes 1–0, then 1–2.
Narration: "I kept winning game one and losing the set. So instead of guessing at teams, I built something to test them."

### 2. What VGC is (20s)
Visual: six cards against six cards. Four light up on each side, two step forward as leads.
Narration: "Doubles. You see all six of theirs, bring four, lead two. Best of three."
Facts: Pokémon Champions VGC, Regulation M-D, 293 legal species, level 50, one Mega Evolution per battle, no duplicate species or items.

### 3. The map (20s)
Visual: the four-system diagram above builds box by box. Reuse it as a small progress marker in scenes 4 to 11.

### 4. Data (30s)
Visual: replay documents stream in, get parsed into structured rows, a counter climbs to 24,808.
Narration: "First it downloads public Showdown replays and turns each battle log into data."
Facts: 24,808 battles. Where players shared team sheets it gets the exact items, abilities, natures and moves: 20,978 complete teams (these count teams per player, so one battle can give two).

### 5. Analysis (35s)
Visual: rows sort into bars for usage; lines connect Pokémon that do well together; a team gets a score that ticks up and down as cards swap in and out.
Narration: "Then it works out what's popular, what wins, what pairs well, and what each common threat is answered by."
Facts: usage, win rates with confidence intervals (show a bar with an error range), most common sets, pair synergy, matchup table, a team scorer (good matchups plus synergy, minus threats with no answer) and a beam search that grows teams one slot at a time.

### 6. Simulation (35s)
Visual: the C++ program on the left, Pokémon Showdown's engine on the right, messages going back and forth: state in, choice out. Then one battle becomes many running in parallel.
Narration: "Battles run on Pokémon Showdown's own engine, so the rules are the real ones. My C++ code makes the decisions."
Facts: Showdown runs as a child process (Node). The damage calculator, stat points and bots are C++. Every team is checked by Showdown's format validator.

### 7. How the bot thinks (50s) — the centrepiece
Visual: a 2v2 board. Branching arrows: our pairs of moves (including switching) against their likely replies (attack, Protect, switch, Tailwind, Trick Room, setup). Each branch is scored: damage and knockouts, who moves first next turn, stat boosts. One line is picked. Then a notepad fills between game 1 and game 2: what they brought, led, protected, switched.
Narration: "Each turn it tries its options against what the opponent is likely to do, and leans away from lines that can go badly. Between games it remembers their habits."
Facts: it looks one turn ahead. It is told the opponent's full team and sets.

### 8. The idea that failed (30s)
Visual: the tree grows two turns deeper, looks impressive, then the win bar collapses. Warm colour.
Narration: "Obviously thinking further ahead is better. It was much worse. It assumed both players would just keep attacking."
Facts: the deeper version won only about 30–40% against the one-turn version. It was removed.
Second beat: remembering game one won 53–59% against the bot without memory; the full bot won 78% against the bot with no look-ahead.

### 9. Evolution (60s)
Visual: 32 random teams as a grid. They battle a wall of opponent teams. Weak ones fade. Survivors mutate (one card swaps) and cross over (two teams mix halves). Strong ones climb the wall and become opponents themselves. A generation counter runs 0 to 8.
Narration: "Breed teams like creatures. Keep what wins, change one thing, try again. And when a team gets good, everyone else has to beat it too."
Facts: 12 real opponent teams from replays plus 1 I lost to; each match a Bo3; champions join the opponents; opponents beaten 9 times in 10 are retired. 160 teams tried, 16,228 series, about 64 minutes.
Chart, best team's win rate by generation: 57.7, 63.3, 64.1, 61.5, 66.0, 76.3, 72.1, 79.7, 74.2. Label it "against an opponent set that keeps changing", so dips make sense.

### 10. The winner (25s)
Visual: six cards revealed one at a time.
Team: Basculegion (Sitrus Berry), Kingambit (Black Glasses), Indeedee-F (Rocky Helmet), Raichu (Raichunite Y), Regidrago (Choice Scarf), Glimmora (Glimmoranite).
Facts: 71.5% of 480 Bo3 series against the final 16 opponents (95% interval 67.3–75.3%).

### 11. The twist (35s)
Visual: the new team against my old team. Scoreboard: 2 out of 100. Rewind, swap which four are chosen and who leads: 10 out of 10. Warm colour on the 2.
Narration: "Same six Pokémon. The problem wasn't the team, it was which four the bot chose to bring."
Facts: 2 of 100 series when the bot picked its own four. 10 of 10 with a four and leads found by testing all 90 lineups, for example Basculegion and Kingambit leading, Regidrago and Glimmora behind.
Caption: "tested against my own bot, not people".

### 12. What's next (20s)
Visual: the diagram from scene 3, with the bring step highlighted as the broken part.
Narration: "Next: teach it to pick its four. Then take it on the ladder."
Facts: not yet tested on the ladder. Other ideas: tune stat points, train a small model to score teams without battling.

## Rules for honesty

- Every win rate here is against this project's own bot, never against humans. Say so on screen at least once in scenes 9 to 11.
- Do not call the team unbeatable or optimal.
