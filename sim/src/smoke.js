'use strict';

const fs = require('fs');
const path = require('path');
const { FORMAT } = require('./engine');
const { toSets, validate, pack } = require('./team');
const { runBattle } = require('./battle');

function load(name) {
    return toSets(JSON.parse(fs.readFileSync(path.join(__dirname, '..', 'teams', name), 'utf8')));
}

async function main() {
    const games = Number(process.argv[2] || 20);
    const a = load('example_a.json');
    const b = load('example_b.json');

    for (const [label, team] of [['A', a], ['B', b]]) {
        const problems = validate(team);
        if (problems) throw new Error(`team ${label} is not legal in ${FORMAT}:\n  ${problems.join('\n  ')}`);
    }
    console.log(`both teams are legal in ${FORMAT}`);
    for (const s of a) console.log(`  ${s.species.padEnd(12)} ${JSON.stringify(s.evs)}`);

    const packedA = pack(a);
    const packedB = pack(b);
    const wins = { A: 0, B: 0, tie: 0, timeout: 0 };
    let turns = 0;
    const started = Date.now();
    for (let seed = 1; seed <= games; seed++) {
        const result = await runBattle(packedA, packedB, { seed });
        if (!(result.winner in wins)) throw new Error(`battle ${seed} ended with winner '${result.winner}'`);
        wins[result.winner]++;
        turns += result.turns;
    }
    const seconds = (Date.now() - started) / 1000;
    console.log(`${games} battles in ${seconds.toFixed(1)}s (${(games / seconds).toFixed(1)}/s), avg ${(turns / games).toFixed(1)} turns:`, wins);
}

main().catch(error => {
    console.error(error.message);
    process.exit(1);
});
