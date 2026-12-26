'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('fs');
const path = require('path');
const { toSets, pack } = require('../src/team');
const { runBattle } = require('../src/battle');

const load = name => pack(toSets(JSON.parse(fs.readFileSync(path.join(__dirname, '..', 'teams', name), 'utf8'))));

test('a battle ends with a winner', async () => {
    const result = await runBattle(load('example_a.json'), load('example_b.json'), { seed: 1 });
    assert.ok(['A', 'B', 'tie'].includes(result.winner), result.winner);
    assert.ok(result.turns > 0);
});

test('the same seed gives the same battle', async () => {
    const a = load('example_a.json');
    const b = load('example_b.json');
    const first = await runBattle(a, b, { seed: 7 });
    const second = await runBattle(a, b, { seed: 7 });
    assert.equal(first.winner, second.winner);
    assert.equal(first.turns, second.turns);
});

test('a turn limit stops a battle that never ends', async () => {
    const result = await runBattle(load('example_a.json'), load('example_b.json'), { seed: 1, maxTurns: 1 });
    assert.equal(result.winner, 'timeout');
});

test('the chosen four are the ones that appear in the battle', async () => {
    const result = await runBattle(load('example_a.json'), load('example_b.json'), { seed: 3, bringA: [0, 1, 2, 3] });
    const switched = new Set(result.log.filter(l => l.startsWith('|switch|p1')).map(l => l.split('|')[3].split(',')[0]));
    for (const name of switched) assert.ok(['Basculegion', 'Golisopod', 'Archaludon', 'Chandelure'].includes(name), name);
});
