# What to use when writing a stat

## Flow
`data_acq parse` -> `data/battles.json` -> `load_battles()` -> `std::vector<BattleEntry>` -> your stat function -> a table you print

Stat functions take the battles in and return a result. Loading and printing live in `main`.

## Three types
**`BattleEntry`** (one game, from `common/types.hpp`)

| Need | Use |
|---|---|
| Loop over both players | `for (Side s : {Side::P1, Side::P2})` |
| A side's team / name / rating / sheet? | `b.team(s)` `b.player(s)` `b.rating(s)` `b.has_sheet(s)` |
| Did this side win? | `b.won(s)` |
| Did anyone win? (false for ties) | `b.winner_side().has_value()` |
| Other side | `opponent(s)` |
| Turns / game in a Bo3 | `b.turns` `b.game_number` (0 = not Bo3) |
| What happened | `b.events` (`turn`, `player` "p1"/"p2", `pokemon`, `event`, `move`, `target`) |

**`Team`** is `std::vector<Pokemon>`. Helpers: `brought_members(team)` `lead_members(team)` `find_member(team, "Rotom")`.

**`Pokemon`** (one team member)

| Need | Use |
|---|---|
| Key for counting (cosmetic formes merged) | `mon.canonical_name()` |
| Species only / full name | `mon.species()` / `mon.name()` |
| Brought / led | `mon.brought()` `mon.lead()` |
| Is a mega | `mon.is_mega()` (only for roster names; in battles use the `"mega"` events) |
| Has an open sheet | `mon.has_build()` |
| Build | `mon.item()` `mon.ability()` `mon.nature()` `mon.moves()` |
| Check build | `mon.has_move("Fake Out")` `mon.has_item(..)` `mon.has_ability(..)` |

## Counting pattern
`operator[]` creates a zeroed entry on first use, so there is no `contains()` / `else`:

```cpp
std::unordered_map<std::string, UsageStats> usage;

for (const BattleEntry& b : battles){
    for (Side s : {Side::P1, Side::P2}){
        for (const Pokemon& mon : b.team(s)){
            UsageStats& u = usage[mon.canonical_name()];
            u.in_team++;
            if (!mon.brought()) continue;
            u.used++;
            if (mon.lead()) u.lead++;
            if (b.winner_side()) (b.won(s) ? u.wins : u.losses)++;
        }
    }
}
```

Key by the name string, not by `Pokemon`: `Pokemon` carries a build and battle state, so it has no `==` or `std::hash`.

Derived numbers (win rate, usage %) are computed when printing, not stored in the struct.
