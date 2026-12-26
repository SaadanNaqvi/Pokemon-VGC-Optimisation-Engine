'use strict';

const { FORMAT, BattleStream, RandomPlayerAI, getPlayerStreams } = require('./engine');

// Picks which Pokemon to bring (1-based team slots) and leaves everything else to the random bot.
class Bot extends RandomPlayerAI {
    constructor(stream, options, bring) {
        super(stream, options);
        this.bring = bring;
        this.stopped = false;
    }

    receiveRequest(request) {
        if (!this.stopped) super.receiveRequest(request);
    }

    chooseTeamPreview(team) {
        if (!this.bring) return 'default';
        const order = this.bring.map(slot => slot + 1);
        for (let i = 1; i <= team.length; i++) {
            if (!order.includes(i)) order.push(i);
        }
        return `team ${order.join('')}`;
    }
}

// Plays one battle to the end. teamA and teamB are packed teams. seed is an integer;
// bringA/bringB are zero-based indexes of the four to bring, or null for the default.
async function runBattle(teamA, teamB, { seed = 1, bringA = null, bringB = null, maxTurns = 100, formatid = FORMAT } = {}) {
    const streams = getPlayerStreams(new BattleStream());
    const prng = [seed, seed + 1, seed + 2, seed + 3];
    const bots = [
        new Bot(streams.p1, { seed: [seed + 10, 2, 3, 4] }, bringA),
        new Bot(streams.p2, { seed: [seed + 20, 2, 3, 4] }, bringB),
    ];
    for (const bot of bots) void bot.start();

    streams.omniscient.write(`>start ${JSON.stringify({ formatid, seed: prng })}\n` +
        `>player p1 ${JSON.stringify({ name: 'A', team: teamA })}\n` +
        `>player p2 ${JSON.stringify({ name: 'B', team: teamB })}`);

    let winner = null;
    let turns = 0;
    let timedOut = false;
    const log = [];
    for await (const chunk of streams.omniscient) {
        for (const line of chunk.split('\n')) {
            log.push(line);
            if (line.startsWith('|turn|')) {
                turns = Number(line.slice(6));
                if (turns > maxTurns) timedOut = true;
            }
            else if (line.startsWith('|win|')) winner = line.slice(5);
            else if (line === '|tie') winner = 'tie';
        }
        if (timedOut) break;
    }
    if (timedOut){
        for (const bot of bots) bot.stopped = true;
        streams.omniscient.destroy();
        streams.p1.destroy();
        streams.p2.destroy();
    }

    return { winner: timedOut ? 'timeout' : winner, turns, log };
}

module.exports = { runBattle };
