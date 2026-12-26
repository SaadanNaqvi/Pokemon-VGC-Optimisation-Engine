'use strict';

const path = require('path');
const fs = require('fs');

const root = path.join(__dirname, '..', 'vendor', 'pokemon-showdown', 'dist');

if (!fs.existsSync(path.join(root, 'sim', 'index.js'))) {
    throw new Error('Pokemon Showdown is not built. Run `npm run setup` in sim/ first.');
}

const sim = require(path.join(root, 'sim'));
const battleStream = require(path.join(root, 'sim', 'battle-stream'));
const { RandomPlayerAI } = require(path.join(root, 'sim', 'tools', 'random-player-ai'));

module.exports = {
    FORMAT: 'gen9championsvgc2026regmd',
    Dex: sim.Dex,
    Teams: sim.Teams,
    TeamValidator: sim.TeamValidator,
    BattleStream: battleStream.BattleStream,
    BattlePlayer: battleStream.BattlePlayer,
    getPlayerStreams: battleStream.getPlayerStreams,
    RandomPlayerAI,
};
