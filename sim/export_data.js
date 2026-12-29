// Dumps the Champions data from the pinned Showdown engine to JSON for the C++ side. No logic here.
const path = require('path');
const fs = require('fs');
const { Dex } = require(path.join(__dirname, 'vendor', 'pokemon-showdown', 'dist', 'sim'));

const dex = Dex.mod('champions');
const pick = (object, keys) => Object.fromEntries(keys.filter(k => object[k] !== undefined).map(k => [k, object[k]]));

const species = dex.species.all().filter(s => s.exists).map(s => ({
    ...pick(s, ['id', 'name', 'baseSpecies', 'forme', 'types', 'baseStats', 'requiredItem', 'requiredItems']),
    abilities: Object.values(s.abilities),
    nfe: s.evos.length > 0,
}));

const moves = dex.moves.all().filter(m => m.exists).map(m => ({
    ...pick(m, ['id', 'name', 'type', 'category', 'basePower', 'priority', 'target', 'multihit', 'recoil', 'drain', 'heal',
        'damage', 'ohko', 'overrideOffensiveStat', 'overrideDefensiveStat', 'overrideOffensivePokemon', 'volatileStatus',
        'sideCondition', 'weather', 'terrain', 'pseudoWeather', 'status', 'forceSwitch', 'selfSwitch', 'boosts', 'selfdestruct']),
    accuracy: m.accuracy === true ? 0 : m.accuracy,
    flags: pick(m.flags, ['contact', 'sound', 'bullet', 'punch', 'bite', 'slicing', 'protect']),
    selfBoosts: m.self && m.self.boosts,
    hasSecondary: !!(m.secondary || (m.secondaries && m.secondaries.length)),
}));

const items = dex.items.all().filter(i => i.exists).map(i => pick(i, ['id', 'name', 'megaStone', 'megaEvolves']));
const natures = dex.natures.all().map(n => pick(n, ['id', 'name', 'plus', 'minus']));
const types = dex.types.all().map(t => ({ name: t.name, damageTaken: t.damageTaken }));

fs.mkdirSync(path.join(__dirname, 'generated'), { recursive: true });
fs.writeFileSync(path.join(__dirname, 'generated', 'dex.json'), JSON.stringify({ species, moves, items, natures, types }));
console.log(`species ${species.length}, moves ${moves.length}, items ${items.length}, natures ${natures.length}, types ${types.length}`);
