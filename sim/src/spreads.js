'use strict';

// Champions uses Stat Points instead of EVs: 66 in total, at most 32 in one stat, IVs fixed at 31.
// stat = base + points + 20 (HP: base + points + 75), then the nature multiplier.
const TOTAL = 66;
const MAX = 32;
const STATS = ['hp', 'atk', 'def', 'spa', 'spd', 'spe'];
const BULKY_ITEMS = new Set(['assaultvest', 'eviolite']);

function toId(text) {
    return String(text).toLowerCase().replace(/[^a-z0-9]/g, '');
}

function empty() {
    return { hp: 0, atk: 0, def: 0, spa: 0, spd: 0, spe: 0 };
}

// The stat a build attacks with: Atk or SpA by its damaging moves, Def for Body Press.
function offensiveStat(dex, species, moves, nature) {
    let physical = 0;
    let special = 0;
    let bodyPress = 0;
    for (const id of moves) {
        const move = dex.moves.get(id);
        if (!move.exists || move.category === 'Status') continue;
        if (move.id === 'bodypress') bodyPress++;
        else if (move.overrideOffensiveStat || move.id === 'foulplay') continue;
        else if (move.category === 'Physical') physical++;
        else special++;
    }
    if (bodyPress > 0 && bodyPress >= physical && bodyPress >= special) return 'def';
    if (physical === 0 && special === 0) return null;
    if (physical !== special) return physical > special ? 'atk' : 'spa';
    if (nature.plus === 'atk' || nature.plus === 'spa') return nature.plus;
    return species.baseStats.atk >= species.baseStats.spa ? 'atk' : 'spa';
}

// A role-based heuristic, not a search: a build is either offensive (attack stat and Speed maxed,
// the rest into HP) or bulky (HP and its defensive stat maxed, the rest into attack or Speed).
// The nature decides what the build is meant to do, and a stat the nature lowers gets nothing.
function optimalSpread(dex, build) {
    const species = dex.species.get(build.species);
    if (!species.exists) throw new Error(`unknown species '${build.species}'`);
    const nature = dex.natures.get(build.nature);
    const moves = build.moves.map(toId);
    const spread = empty();

    let remaining = TOTAL;
    const give = (stat, amount) => {
        if (!stat || nature.minus === stat) return;
        const points = Math.min(amount, MAX - spread[stat], remaining);
        spread[stat] += points;
        remaining -= points;
    };

    const attack = offensiveStat(dex, species, moves, nature);
    const bulky = nature.plus === 'def' || nature.plus === 'spd' || BULKY_ITEMS.has(toId(build.item || ''));
    const wantsSpeed = !moves.includes('trickroom') && nature.minus !== 'spe';
    const weakerDefence = species.baseStats.def <= species.baseStats.spd ? 'def' : 'spd';
    const defence = nature.plus === 'def' || nature.plus === 'spd' ? nature.plus : weakerDefence;

    if (bulky) {
        give('hp', MAX);
        give(defence, MAX);
        give(attack, MAX);
        if (wantsSpeed) give('spe', MAX);
    } else {
        give(attack, MAX);
        if (wantsSpeed) give('spe', MAX);
        give('hp', MAX);
    }
    give(defence, MAX);
    for (const stat of STATS) give(stat, MAX);
    return spread;
}

module.exports = { optimalSpread, TOTAL, MAX, STATS };
