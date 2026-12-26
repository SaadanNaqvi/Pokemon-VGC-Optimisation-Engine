'use strict';

const { Dex, Teams, TeamValidator, FORMAT } = require('./engine');
const { optimalSpread } = require('./spreads');

// A build as the C++ analysis stores it: ids for the item, ability and moves.
// { species: 'Sneasler', item: 'whiteherb', ability: 'unburden', nature: 'adamant', moves: ['closecombat', ...] }
function toSet(build) {
    const species = Dex.species.get(build.species);
    if (!species.exists) throw new Error(`unknown species '${build.species}'`);

    const item = Dex.items.get(build.item);
    const ability = Dex.abilities.get(build.ability);
    const nature = Dex.natures.get(build.nature);
    if (!item.exists) throw new Error(`${build.species}: unknown item '${build.item}'`);
    if (!ability.exists) throw new Error(`${build.species}: unknown ability '${build.ability}'`);
    if (!nature.exists) throw new Error(`${build.species}: unknown nature '${build.nature}'`);

    const moves = build.moves.map(id => {
        const move = Dex.moves.get(id);
        if (!move.exists) throw new Error(`${build.species}: unknown move '${id}'`);
        return move.name;
    });

    return {
        name: species.name,
        species: species.name,
        item: item.name,
        ability: ability.name,
        nature: nature.name,
        moves,
        gender: '',
        evs: optimalSpread(Dex, build),
        ivs: { hp: 31, atk: 31, def: 31, spa: 31, spd: 31, spe: 31 },
        level: 50,
    };
}

function toSets(builds) {
    return builds.map(toSet);
}

// null when the team is legal in Reg M-D, otherwise the list of problems
function validate(sets, formatid = FORMAT) {
    return TeamValidator.get(formatid).validateTeam(sets);
}

function pack(sets) {
    return Teams.pack(sets);
}

module.exports = { toSet, toSets, validate, pack };
