// SmartPlayer's search: every pair of our actions is played out against the opponent's likely
// pairs of replies (attacks, Protect, switches, Tailwind, Trick Room, setup). The position each
// leaves behind is scored too (who moves first, stat boosts), and the pair with the best mix of
// worst and average outcome is chosen.
#include "sim/smart_player.hpp"

#include <algorithm>
#include <map>
#include <optional>

namespace{
    // How much the worst reply counts against the average one
    constexpr double kCaution = 0.25;
    // How often a foe that may Protect does, healthy and nearly knocked out
    constexpr double kProtectRate = 0.15;
    constexpr double kWeakProtectRate = 0.35;
    constexpr double kPosition = 0.06;
    // What they do besides attacking; switches and Protects are learned over a series
    constexpr double kSwitchRate = 0.12;
    constexpr double kSupportRate = 0.2;
    constexpr double kPriorTurns = 10;
    // What the position after the turn is worth: moving first, and boosts
    constexpr double kSpeedEdge = 0.15;
    constexpr double kBoostEdge = 0.1;
    constexpr double kSwitchCost = 0.08;
    constexpr size_t kFoeAttacks = 3;

    struct Action{
        const MoveData* move = nullptr; // nullptr with bench < 0 is a pass
        int target = -1;                // foe slot for a single-target move, from the user's side
        int bench = -1;                 // team position to switch to
        std::string text;
        double bonus = 0;               // value of a status move the simulation does not play out
        double chance = 1;              // how likely a foe is to pick this
    };

    struct Unit{
        Mon mon;
        int index = -1; // position in that team
        bool present = false;
        bool protect = false;
        bool redirect = false;
        bool flinched = false;
        bool acted = false;
    };

    // Everything a turn can change. Slots 0 and 1 are ours, 2 and 3 theirs.
    struct State{
        std::array<Unit, 4> on;
        std::array<std::vector<std::pair<int, Mon>>, 2> bench;
        std::array<int, 2> tailwind{0, 0}; // turns left
        int trick_room = 0;
    };

    bool alive(const Unit& u){ return u.present && u.mon.hp > 0; }

    double worth(const Mon& m){ return m.hp > 0 ? 0.5 + m.hp : 0.0; }

    bool is_protect_move(const std::string& id){
        return id == "protect" || id == "detect" || id == "spikyshield" || id == "kingsshield" || id == "banefulbunker" || id == "silktrap" || id == "burningbulwark" || id == "obstruct";
    }

    int priority_of(const Mon& user, const MoveData& move, const std::string& terrain){
        int p = move.priority;
        if (move.id == "grassyglide" && terrain == "grassy" && is_grounded(user)) p += 1;
        if (move.category == Category::Status && user.ability == "prankster") p += 1;
        return p;
    }

    void boost(Mon& m, size_t stat, int amount){
        if (m.ability == "contrary") amount = -amount;
        m.boosts[stat] = std::clamp(m.boosts[stat] + amount, -6, 6);
    }

    bool is_setup(const MoveData& m){
        return m.category == Category::Status && m.target == "self" && std::any_of(m.boosts.begin(), m.boosts.end(), [](int b){ return b > 0; });
    }

    // Status moves the simulation plays out itself
    bool is_played(const MoveData& m){
        return m.id == "tailwind" || m.id == "trickroom" || is_setup(m);
    }

    double total(const State& s){
        double sum = 0;
        for (size_t i = 0; i < 4; i++){
            if (s.on[i].present) sum += (i < 2 ? 1 : -1) * worth(s.on[i].mon);
        }
        for (size_t side = 0; side < 2; side++){
            for (const auto& [index, mon] : s.bench[side]) sum += (side == 0 ? 1 : -1) * worth(mon);
        }
        return sum;
    }
}

void apply_intimidate(Mon& target){
    const std::string& a = target.ability;
    if (a == "clearbody" || a == "whitesmoke" || a == "hypercutter" || a == "innerfocus" || a == "owntempo" || a == "oblivious" || a == "scrappy" || a == "fullmetalbody") return;
    if (a == "guarddog"){
        boost(target, 1, 1);
        return;
    }
    boost(target, 1, -1);
    if (a == "defiant") boost(target, 1, 2);
    if (a == "competitive") boost(target, 3, 2);
}

std::string SmartPlayer::search_moves(const Request& request){
    const CalcContext base = context();

    // Mega: the bigger stat gain goes first, and each side gets one
    int my_mega = -1, best_gain = -1;
    for (size_t i = 0; i < request.active.size() && i < 2; i++){
        const int index = own_active_[i];
        if (index < 0 || !request.active[i] || !request.active[i]->can_mega) continue;
        Mon copy = own_[static_cast<size_t>(index)];
        if (!mega_evolve(*dex_, copy)) continue;
        int gain = 0;
        for (int v : copy.species->base) gain += v;
        for (int v : own_[static_cast<size_t>(index)].species->base) gain -= v;
        if (gain > best_gain){
            best_gain = gain;
            my_mega = static_cast<int>(i);
        }
    }

    State now;
    for (size_t i = 0; i < 2; i++){
        const int index = own_active_[i];
        if (index < 0 || i >= request.active.size() || !request.active[i]) continue;
        Unit& u = now.on[i];
        u.mon = own_[static_cast<size_t>(index)];
        u.index = index;
        u.present = u.mon.hp > 0;
        if (static_cast<int>(i) == my_mega) mega_evolve(*dex_, u.mon);
    }
    bool foe_mega_used = std::any_of(foes_.begin(), foes_.end(), [](const Mon& m){ return m.megaed; });
    for (size_t i = 0; i < 2; i++){
        const int index = foe_active_[i];
        if (index < 0) continue;
        Unit& u = now.on[2 + i];
        u.mon = foes_[static_cast<size_t>(index)];
        u.index = index;
        u.present = u.mon.hp > 0;
        if (!foe_mega_used && u.present) foe_mega_used = mega_evolve(*dex_, u.mon);
    }
    for (const SidePokemon& p : request.pokemon){
        const int index = own_index(p.species);
        if (index >= 0 && !p.active && !p.fainted) now.bench[0].emplace_back(index, own_[static_cast<size_t>(index)]);
    }
    for (size_t j = 0; j < foes_.size(); j++){
        const int index = static_cast<int>(j);
        if (index == foe_active_[0] || index == foe_active_[1] || foes_[j].hp <= 0) continue;
        // once four have shown, the rest stayed home; in later games expect the same four
        if (foe_seen_.size() >= 4 && !foe_seen_.contains(index)) continue;
        if (foe_seen_.size() < 4 && foe_brought_.size() >= 4 && !foe_brought_.contains(index) && !foe_seen_.contains(index)) continue;
        now.bench[1].emplace_back(index, foes_[j]);
    }
    for (size_t side = 0; side < 2; side++){
        if (tailwind_[side]) now.tailwind[side] = std::max(1, 4 - (turn_ - tailwind_since_[side]));
    }
    if (trick_room_) now.trick_room = std::max(1, 5 - (turn_ - trick_room_since_));
    for (auto& side : now.bench){
        for (auto& [index, mon] : side) mon.boosts = {};
    }

    const auto speed = [&](const State& s, size_t unit){
        const size_t side = unit / 2;
        double v = speed_of(side == 0, s.on[unit].mon);
        if (tailwind_[side]) v /= 2;
        if (s.tailwind[side] > 0) v *= 2;
        return v;
    };

    // Brings `index` in from the bench at `unit`
    const auto swap_in = [&](State& s, size_t unit, int index){
        auto& bench = s.bench[unit / 2];
        const auto it = std::find_if(bench.begin(), bench.end(), [&](const auto& entry){ return entry.first == index; });
        if (it == bench.end()) return;
        const std::pair<int, Mon> in = *it;
        bench.erase(it);
        Unit& slot = s.on[unit];
        if (slot.present){
            slot.mon.boosts = {};
            bench.emplace_back(slot.index, slot.mon);
        }
        slot = Unit{};
        slot.mon = in.second;
        slot.index = in.first;
        slot.present = true;
        slot.acted = true;
        if (slot.mon.ability == "intimidate"){
            const size_t other = unit < 2 ? 2 : 0;
            for (size_t f = other; f < other + 2; f++) if (alive(s.on[f])) apply_intimidate(s.on[f].mon);
        }
    };

    // One turn of the given actions; returns the bonuses of our unsimulated status moves
    const auto play = [&](State& s, const std::array<const Action*, 4>& actions) -> double{
        std::array<Unit, 4>& units = s.on;
        double bonus = 0;
        for (Unit& u : units) u.protect = u.redirect = u.flinched = u.acted = false;
        for (size_t i = 0; i < 4; i++){
            if (actions[i]->bench >= 0) swap_in(s, i, actions[i]->bench);
        }

        struct Turn{
            size_t user;
            int priority;
            double speed;
        };
        std::array<Turn, 4> order{};
        size_t count = 0;
        for (size_t i = 0; i < 4; i++){
            const Action& a = *actions[i];
            if (!alive(units[i]) || !a.move || a.bench >= 0) continue;
            if (is_protect_move(a.move->id)){
                // a second Protect in a row almost always fails
                const auto last = i < 2 ? last_protect_.find(own_active_[i]) : last_protect_.end();
                units[i].protect = !(i < 2 && last != last_protect_.end() && turn_ - last->second <= 1);
                units[i].acted = true;
                continue;
            }
            if (a.move->id == "followme" || a.move->id == "ragepowder"){
                units[i].redirect = true;
                units[i].acted = true;
                continue;
            }
            order[count++] = {i, priority_of(units[i].mon, *a.move, terrain_), speed(s, i)};
        }
        const bool reversed = s.trick_room > 0;
        std::stable_sort(order.begin(), order.begin() + static_cast<std::ptrdiff_t>(count), [&](const Turn& a, const Turn& b){
            if (a.priority != b.priority) return a.priority > b.priority;
            return reversed ? a.speed < b.speed : a.speed > b.speed;
        });

        for (size_t n = 0; n < count; n++){
            const size_t at_user = order[n].user;
            Unit& user = units[at_user];
            const Action& a = *actions[at_user];
            const MoveData& move = *a.move;
            if (!alive(user) || user.flinched) continue;
            user.acted = true;
            const bool ours = at_user < 2;
            if (move.category == Category::Status){
                if (ours) bonus += a.bonus;
                if (move.id == "tailwind" && s.tailwind[at_user / 2] == 0) s.tailwind[at_user / 2] = 4;
                else if (move.id == "trickroom") s.trick_room = s.trick_room > 0 ? 0 : 5;
                else if (is_setup(move)){
                    for (size_t k = 1; k < 6; k++) if (move.boosts[k] != 0) boost(user.mon, k, move.boosts[k]);
                }
                continue;
            }

            const size_t enemy = ours ? 2 : 0;
            std::array<size_t, 3> targets{};
            size_t hit = 0;
            if (move.hits_all_foes()){
                for (size_t k = 0; k < 2; k++) if (alive(units[enemy + k])) targets[hit++] = enemy + k;
                if (move.target == "allAdjacent" && alive(units[at_user ^ 1])) targets[hit++] = at_user ^ 1;
            }
            else{
                size_t at = enemy + static_cast<size_t>(std::max(0, a.target));
                if (!alive(units[at])) at ^= 1;
                const bool powder_proof = user.mon.has_type("Grass") || user.mon.ability == "overcoat" || user.mon.item == "safetygoggles";
                for (size_t k = 0; k < 2; k++){
                    const Unit& u = units[enemy + k];
                    if (alive(u) && u.redirect && !powder_proof) at = enemy + k;
                }
                if (alive(units[at])) targets[hit++] = at;
            }

            CalcContext ctx = base;
            ctx.spread = hit > 1;
            bool landed = false;
            for (size_t k = 0; k < hit; k++){
                const size_t at = targets[k];
                Unit& foe = units[at];
                if (foe.protect) continue;
                if (terrain_ == "psychic" && order[n].priority > 0 && is_grounded(foe.mon)) continue;
                if (move.id == "suckerpunch" || move.id == "thunderclap"){
                    const Action& other = *actions[at];
                    if (foe.acted || !other.move || other.bench >= 0 || other.move->category == Category::Status) continue;
                }
                const Damage d = calc_damage(*dex_, user.mon, foe.mon, move, ctx);
                if (d.immune) continue;
                double dealt = d.avg * move_hits(move) * move_accuracy(move, user.mon);
                if (foe.mon.item == "focussash" && foe.mon.hp >= 1.0 && dealt >= foe.mon.hp && move_hits(move) <= 1) dealt = foe.mon.hp - 0.01;
                dealt = std::min(dealt, foe.mon.hp);
                foe.mon.hp -= dealt;
                landed = true;
                if (move.id == "fakeout" && foe.mon.ability != "innerfocus" && foe.mon.item != "covertcloak") foe.flinched = true;
                if (move.recoil_num > 0) user.mon.hp -= dealt * foe.mon.stats[0] * move.recoil_num / move.recoil_den / user.mon.stats[0];
            }
            if (landed){
                if (user.mon.item == "lifeorb") user.mon.hp -= 0.1;
                for (size_t k = 1; k < 6; k++) if (move.self_boosts[k] != 0) boost(user.mon, k, move.self_boosts[k]);
                if (move.self_destruct) user.mon.hp = 0;
            }
            user.mon.hp = std::max(0.0, user.mon.hp);
        }

        for (int& turns : s.tailwind) turns = std::max(0, turns - 1);
        s.trick_room = std::max(0, s.trick_room - 1);
        return bonus;
    };

    // The bench Pokemon that would do best against what is standing on the other side
    const auto best_bench = [&](const State& s, size_t side) -> int{
        int best = -1;
        double best_score = -1e9;
        const size_t enemy = side == 0 ? 2 : 0;
        for (const auto& [index, mon] : s.bench[side]){
            if (mon.hp <= 0) continue;
            double score = 0.2 * mon.hp;
            for (size_t k = 0; k < 2; k++){
                const Unit& foe = s.on[enemy + k];
                if (!alive(foe)) continue;
                score += std::min(1.0, best_move(*dex_, mon, foe.mon, base).value) - std::min(1.0, best_move(*dex_, foe.mon, mon, base).value);
            }
            if (score > best_score){
                best_score = score;
                best = index;
            }
        }
        return best;
    };

    // Our options per slot
    std::array<std::vector<Action>, 2> mine;
    for (size_t slot = 0; slot < request.active.size() && slot < 2; slot++){
        const bool dead = slot >= request.pokemon.size() || request.pokemon[slot].fainted || request.pokemon[slot].commanding;
        const int index = own_active_[slot];
        if (dead || !request.active[slot] || index < 0){
            mine[slot].push_back({nullptr, -1, -1, "pass", 0});
            continue;
        }
        const ActiveSlot& active = *request.active[slot];
        const Mon& me = now.on[slot].mon;
        for (size_t j = 0; j < active.moves.size(); j++){
            const MoveOption& option = active.moves[j];
            if (option.disabled) continue;
            const MoveData* move = dex_->move(option.id);
            if (!move) continue;
            if (features_.fakeout && (move->id == "fakeout" || move->id == "firstimpression") && !just_arrived(index)) continue;

            const std::string text = "move " + std::to_string(j + 1);
            const bool aimed = option.target == "normal" || option.target == "any" || option.target == "adjacentFoe";
            const auto suffix = [&](int target) -> std::string{
                if (request.active.size() < 2) return "";
                if (aimed) return " " + std::to_string(target);
                if (option.target == "adjacentAlly") return " -" + std::to_string((slot ^ 1) + 1);
                if (option.target == "adjacentAllyOrSelf") return " -" + std::to_string(slot + 1);
                return "";
            };

            if (move->category == Category::Status){
                int target = 0;
                double bonus = 0;
                const bool simulated = is_protect_move(move->id) || move->id == "followme" || move->id == "ragepowder" || (features_.plan && is_played(*move));
                if (!simulated) bonus = support_value(me, *move, slot, request, target);
                mine[slot].push_back({move, target > 0 ? target - 1 : 0, -1, text + suffix(target > 0 ? target : 1), bonus});
            }
            else if (aimed){
                for (int k : alive_foe_slots()) mine[slot].push_back({move, k, -1, text + suffix(k + 1), 0});
            }
            else mine[slot].push_back({move, 0, -1, text + suffix(1), 0});
        }
        if (features_.switching && !active.trapped && !just_arrived(index)){
            for (size_t j = 0; j < request.pokemon.size(); j++){
                const SidePokemon& p = request.pokemon[j];
                const int bench = own_index(p.species);
                if (p.active || p.fainted || bench < 0) continue;
                mine[slot].push_back({nullptr, -1, bench, "switch " + std::to_string(j + 1), 0});
            }
        }
        if (mine[slot].empty()) mine[slot].push_back({nullptr, -1, -1, "move 1", 0});
    }
    for (std::vector<Action>& list : mine){
        if (list.empty()) list.push_back({nullptr, -1, -1, "pass", 0});
    }

    // Their likely options. How often they Protect or switch is learned from earlier turns.
    const auto learned = [&](int count, double prior){
        return (count + prior * kPriorTurns) / (foe_turns_ + kPriorTurns);
    };
    std::array<std::vector<Action>, 2> theirs;
    for (size_t slot = 0; slot < 2; slot++){
        const Unit& u = now.on[2 + slot];
        std::vector<std::pair<double, Action>> attacks;
        std::vector<Action> support;
        std::optional<Action> shield, leave;
        if (alive(u)){
            const auto arrived = foe_switched_in_.find(u.index);
            const bool fresh = arrived == foe_switched_in_.end() ? turn_ <= 1 : turn_ - arrived->second <= 1;
            const auto last = foe_protect_.find(u.index);
            const bool protected_last = last != foe_protect_.end() && turn_ - last->second <= 1;
            for (const std::string& id : u.mon.moves){
                const MoveData* move = dex_->move(id);
                if (!move) continue;
                if (is_protect_move(move->id)){
                    if (!protected_last) shield = Action{move, 0, -1, "", 0};
                    continue;
                }
                if (move->category == Category::Status){
                    if (!features_.plan) continue;
                    const bool useful = move->id == "tailwind" ? now.tailwind[1] == 0 : is_played(*move) || move->id == "followme" || move->id == "ragepowder";
                    if (useful) support.push_back({move, 0, -1, "", 0});
                    continue;
                }
                if (move->id == "fakeout" && !fresh) continue;
                for (int k = 0; k < 2; k++){
                    const Unit& target = now.on[static_cast<size_t>(k)];
                    if (!alive(target)) continue;
                    double value = expected_damage(*dex_, u.mon, target.mon, *move, base);
                    if (move->priority > 0) value += 0.3;
                    attacks.push_back({value, {move, k, -1, "", 0}});
                    if (move->spread()) break;
                }
            }
            if (features_.plan){
                const int bench = best_bench(now, 1);
                if (bench >= 0) leave = Action{nullptr, -1, bench, "", 0};
            }
        }
        std::stable_sort(attacks.begin(), attacks.end(), [](const auto& a, const auto& b){ return a.first > b.first; });
        if (attacks.size() > kFoeAttacks) attacks.resize(kFoeAttacks);

        const double protect = !shield ? 0.0 : std::min(0.5, learned(foe_protects_, u.mon.hp < 0.35 ? kWeakProtectRate : kProtectRate));
        const double swap = !leave ? 0.0 : std::min(0.4, learned(foe_switches_, kSwitchRate));
        const double assist = support.empty() ? 0.0 : kSupportRate;
        const double attack = attacks.empty() ? 0.0 : std::max(0.1, 1.0 - protect - swap - assist);
        const double sum = attack + protect + swap + assist;
        double weight = 0;
        for (const auto& [value, action] : attacks) weight += value + 0.05;
        for (auto& [value, action] : attacks){
            action.chance = attack / sum * (value + 0.05) / weight;
            theirs[slot].push_back(action);
        }
        for (Action& action : support){
            action.chance = assist / sum / static_cast<double>(support.size());
            theirs[slot].push_back(action);
        }
        if (shield){
            shield->chance = protect / sum;
            theirs[slot].push_back(*shield);
        }
        if (leave){
            leave->chance = swap / sum;
            theirs[slot].push_back(*leave);
        }
        if (theirs[slot].empty()) theirs[slot].push_back({});
    }

    std::map<int, double> positions;
    const auto position = [&](const Unit& u){
        const auto found = positions.find(u.index);
        if (found != positions.end()) return found->second;
        return positions[u.index] = matchup(u.mon);
    };

    struct Pair{
        const Action* first;
        const Action* second;
        double score;
    };
    // Who moves first among those still standing (Tailwind and Trick Room included), and boosts
    const auto standing = [&](const State& s){
        double value = 0;
        for (size_t i = 0; i < 2; i++){
            for (size_t j = 2; j < 4; j++){
                if (!alive(s.on[i]) || !alive(s.on[j])) continue;
                const double a = speed(s, i), b = speed(s, j);
                if (a != b) value += ((a > b) != (s.trick_room > 0) ? kSpeedEdge : -kSpeedEdge) / 4;
            }
        }
        for (size_t i = 0; i < 4; i++){
            if (!alive(s.on[i])) continue;
            const auto& b = s.on[i].mon.boosts;
            value += (i < 2 ? kBoostEdge : -kBoostEdge) * s.on[i].mon.hp * (b[1] + b[3] + 0.5 * b[5]);
        }
        return value;
    };
    const double start = total(now);
    const auto evaluate = [&](const Pair& pair){
        double worst = 1e18, mean = 0, weight = 0;
        for (const Action& x : theirs[0]){
            for (const Action& y : theirs[1]){
                State s = now;
                double value = play(s, {pair.first, pair.second, &x, &y});
                value += total(s) - start;
                if (features_.plan) value += standing(s);
                for (size_t i = 0; i < 2; i++) if (alive(s.on[i])) value += kPosition * position(s.on[i]);
                value -= kSwitchCost * ((pair.first->bench >= 0) + (pair.second->bench >= 0));
                const double chance = x.chance * y.chance;
                worst = std::min(worst, value);
                mean += value * chance;
                weight += chance;
            }
        }
        return kCaution * worst + (1 - kCaution) * mean / weight;
    };

    Pair chosen{nullptr, nullptr, -1e18};
    for (const Action& first_option : mine[0]){
        for (const Action& second_option : mine[1]){
            if (first_option.bench >= 0 && first_option.bench == second_option.bench) continue;
            Pair pair{&first_option, &second_option, 0};
            pair.score = evaluate(pair);
            if (pair.score > chosen.score) chosen = pair;
        }
    }

    const Action& first = *chosen.first;
    const Action& second = *chosen.second;
    std::string choice = first.text + (my_mega == 0 && first.move ? " mega" : "");
    if (request.active.size() > 1) choice += ", " + second.text + (my_mega == 1 && second.move ? " mega" : "");
    return choice;
}
