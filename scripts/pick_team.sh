#!/usr/bin/env bash
# Plays the best teams of several vgc_evolve runs against each other and ranks them.
# Usage: scripts/pick_team.sh GAMES_PER_PAIR TEAMS_PER_RUN RUN_DIR...
#   scripts/pick_team.sh 100 2 sim/generated/evolved_s1 sim/generated/evolved_s2 ...
set -euo pipefail

games=${1:?games per pair}
per=${2:?teams per run}
shift 2
[ $# -ge 2 ] || { echo "need at least two run folders" >&2; exit 1; }

files=()
for dir in "$@"; do
  for n in $(seq 1 "$per"); do
    [ -f "$dir/team_$n.json" ] && files+=("$dir/team_$n.json")
  done
done
count=${#files[@]}
echo "$count teams, $((count * (count - 1) / 2)) pairings of $games games"

results=$(mktemp)
for ((i = 0; i < count; i++)); do
  for ((j = i + 1; j < count; j++)); do
    pct=$(build/vgc_sim "${files[$i]}" "${files[$j]}" --games "$games" --no-validate | grep "A wins" | sed -E 's/.*A wins ([0-9.]+)%.*/\1/')
    echo "$i $j $pct" >> "$results"
    echo "  $(basename "$(dirname "${files[$i]}")")/$(basename "${files[$i]}") vs $(basename "$(dirname "${files[$j]}")")/$(basename "${files[$j]}"): $pct%"
  done
done

echo
echo "average win rate against the other candidates (best first):"
awk -v n="$count" '{ sum[$1] += $3; sum[$2] += 100 - $3; played[$1]++; played[$2]++; worst_i = (($1 in worst) ? worst[$1] : 101); if ($3 < worst_i) worst[$1] = $3; worst_j = (($2 in worst) ? worst[$2] : 101); if (100 - $3 < worst_j) worst[$2] = 100 - $3 }
  END { for (k = 0; k < n; k++) printf "%d %.1f %.1f\n", k, sum[k] / played[k], worst[k] }' "$results" | sort -k2 -nr | while read -r idx avg worst; do
  file=${files[$idx]}
  mons=$(grep -o '"species": "[^"]*"' "$file" | sed 's/"species": "//; s/"//' | tr '\n' ' ')
  printf "%5s%%  (worst matchup %5s%%)  %s\n        %s\n" "$avg" "$worst" "$file" "$mons"
done
rm -f "$results"
