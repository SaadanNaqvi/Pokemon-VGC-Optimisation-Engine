'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const { Dex } = require('../src/engine');
const { optimalSpread, TOTAL, MAX, STATS } = require('../src/spreads');

const sum = spread => STATS.reduce((total, stat) => total + spread[stat], 0);

function build(species, nature, moves, item = 'leftovers') {
    return { species, nature, moves, item, ability: '' };
}

test('an offensive build maxes its attack and Speed and puts the last points in HP', () => {
    const spread = optimalSpread(Dex, build('Sneasler', 'adamant', ['closecombat', 'fakeout', 'gunkshot', 'protect']));
    assert.deepEqual(spread, { hp: 2, atk: 32, def: 0, spa: 0, spd: 0, spe: 32 });
});

test('a special attacker invests in Special Attack', () => {
    const spread = optimalSpread(Dex, build('Chandelure', 'modest', ['heatwave', 'overheat', 'protect', 'shadowball']));
    assert.equal(spread.spa, 32);
    assert.equal(spread.atk, 0);
    assert.equal(spread.spe, 32);
});

test('Trick Room or a Speed-lowering nature gets no Speed', () => {
    const trickRoom = optimalSpread(Dex, build('Indeedee-F', 'bold', ['followme', 'helpinghand', 'protect', 'trickroom']));
    assert.equal(trickRoom.spe, 0);
    const brave = optimalSpread(Dex, build('Kingambit', 'brave', ['kowtowcleave', 'suckerpunch', 'swordsdance', 'protect']));
    assert.equal(brave.spe, 0);
    assert.equal(brave.atk, 32);
});

test('a nature never gets points in the stat it lowers', () => {
    const spread = optimalSpread(Dex, build('Pelipper', 'bold', ['hurricane', 'tailwind', 'weatherball', 'wideguard']));
    assert.equal(spread.atk, 0);
});

test('a bulky nature maxes HP and the boosted defence first', () => {
    const spread = optimalSpread(Dex, build('Incineroar', 'careful', ['fakeout', 'flareblitz', 'partingshot', 'taunt']));
    assert.equal(spread.hp, 32);
    assert.equal(spread.spd, 32);
    assert.equal(sum(spread), TOTAL);
});

test('every spread uses all 66 points with at most 32 in one stat', () => {
    const natures = ['adamant', 'modest', 'jolly', 'timid', 'bold', 'calm', 'careful', 'impish', 'brave', 'quiet', 'relaxed', 'sassy', 'serious'];
    const species = ['Sneasler', 'Kingambit', 'Pelipper', 'Archaludon', 'Indeedee-F', 'Dragonite', 'Ceruledge', 'Gardevoir'];
    const moves = [['closecombat'], ['hurricane'], ['bodypress', 'ironhead'], ['protect'], ['trickroom', 'psychic']];
    for (const s of species) {
        for (const nature of natures) {
            for (const m of moves) {
                const spread = optimalSpread(Dex, build(s, nature, m));
                assert.equal(sum(spread), TOTAL, `${s} ${nature} ${m}`);
                for (const stat of STATS) assert.ok(spread[stat] >= 0 && spread[stat] <= MAX, `${s} ${nature} ${stat}`);
            }
        }
    }
});

test('Body Press builds invest in Defense', () => {
    const spread = optimalSpread(Dex, build('Archaludon', 'bold', ['bodypress', 'ironhead', 'protect', 'dracometeor']));
    assert.equal(spread.def, 32);
});

test('an unknown species is an error', () => {
    assert.throws(() => optimalSpread(Dex, build('Nopemon', 'adamant', [])), /unknown species/);
});
