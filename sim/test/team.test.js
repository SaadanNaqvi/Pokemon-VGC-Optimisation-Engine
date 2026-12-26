'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('fs');
const path = require('path');
const { toSet, toSets, validate, pack } = require('../src/team');

function load(name) {
    return JSON.parse(fs.readFileSync(path.join(__dirname, '..', 'teams', name), 'utf8'));
}

test('ids become Showdown names with level 50 and maxed IVs', () => {
    const set = toSet({ species: 'Sneasler', item: 'whiteherb', ability: 'unburden', nature: 'adamant', moves: ['closecombat', 'fakeout'] });
    assert.equal(set.species, 'Sneasler');
    assert.equal(set.item, 'White Herb');
    assert.equal(set.ability, 'Unburden');
    assert.deepEqual(set.moves, ['Close Combat', 'Fake Out']);
    assert.equal(set.level, 50);
    assert.ok(Object.values(set.ivs).every(iv => iv === 31));
});

test('unknown names are errors', () => {
    const base = { species: 'Sneasler', item: 'whiteherb', ability: 'unburden', nature: 'adamant', moves: ['fakeout'] };
    assert.throws(() => toSet({ ...base, species: 'Nopemon' }), /unknown species/);
    assert.throws(() => toSet({ ...base, item: 'nothing' }), /unknown item/);
    assert.throws(() => toSet({ ...base, ability: 'nothing' }), /unknown ability/);
    assert.throws(() => toSet({ ...base, nature: 'nothing' }), /unknown nature/);
    assert.throws(() => toSet({ ...base, moves: ['nothing'] }), /unknown move/);
});

test('the example teams are legal in Reg M-D', () => {
    for (const name of ['example_a.json', 'example_b.json']) {
        assert.equal(validate(toSets(load(name))), null, name);
    }
});

test('the validator rejects an illegal team', () => {
    const sets = toSets(load('example_a.json'));
    sets[1] = { ...sets[1], item: sets[0].item };
    const problems = validate(sets);
    assert.ok(problems && problems.length > 0);
});

test('packing produces one string for six Pokemon', () => {
    const packed = pack(toSets(load('example_a.json')));
    assert.equal(packed.split(']').length, 6);
});
