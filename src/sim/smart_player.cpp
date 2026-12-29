#include "sim/smart_player.hpp"

#include <algorithm>
#include <cmath>

#include "common/util.hpp"

namespace{
    constexpr double kKoBonus = 0.5;
    constexpr double kFakeOutBonus = 0.45;
    constexpr double kAllyPenalty = 1.2;
    constexpr double kDefaultStatus = 0.08;

    bool in(const std::string& id, std::initializer_list<const char*> ids){
        return std::any_of(ids.begin(), ids.end(), [&](const char* x){ return id == x; });
    }

    bool is_protect(const std::string& id){
        return in(id, {"protect", "detect", "spikyshield", "kingsshield", "banefulbunker", "silktrap", "burningbulwark", "obstruct"});
    }

    bool is_two_turn(const std::string& id){
        return in(id, {"solarbeam", "skyattack", "meteorbeam", "electroshot", "razorwind", "skullbash", "freezeshock", "iceburn", "geomancy"});
    }

    bool needs_recharge(const std::string& id){
        return in(id, {"hyperbeam", "gigaimpact", "blastburn", "frenzyplant", "hydrocannon", "rockwrecker", "roaroftime", "prismaticlaser", "eternabeam"});
    }

    // Pokemon positions look like "p2a: Name"; returns {side, slot, name}
    struct Position{
        std::string side;
        int slot = 0;
        std::string name;
    };

    Position parse_position(const std::string& text){
        Position p;
        if (text.size() < 3) return p;
        p.side = text.substr(0, 2);
        p.slot = text[2] == 'b' ? 1 : 0;
        const size_t colon = text.find(": ");
        p.name = colon == std::string::npos ? "" : text.substr(colon + 2);
        return p;
    }

    // "55/100", "55/100 par" or "0 fnt" as a fraction of full health
    double parse_hp(const std::string& text){
        if (text.find("fnt") != std::string::npos) return 0.0;
        const size_t slash = text.find('/');
        if (slash == std::string::npos) return 1.0;
        const double current = std::stod(text.substr(0, slash));
        const double maximum = std::max(1.0, std::stod(text.substr(slash + 1)));
        return current / maximum;
    }

    std::string parse_status(const std::string& text){
        const size_t space = text.find(' ');
        if (space == std::string::npos) return "";
        const std::string status = text.substr(space + 1);
        return status == "fnt" ? "" : status;
    }

    std::string weather_name(const std::string& name){
        const std::string id = to_id(name);
        if (id == "raindance" || id == "primordialsea") return "rain";
        if (id == "sunnyday" || id == "desolateland") return "sun";
        if (id == "sandstorm") return "sand";
        if (id == "snowscape" || id == "snow" || id == "hail") return "snow";
        return "";
    }

    std::string terrain_name(const std::string& move_text){
        const std::string id = to_id(move_text);
        if (id == "moveelectricterrain") return "electric";
        if (id == "movegrassyterrain") return "grassy";
        if (id == "movepsychicterrain") return "psychic";
        if (id == "movemistyterrain") return "misty";
        return "";
    }

    int base_stat_total(const SpeciesData& s){
        int total = 0;
        for (int v : s.base) total += v;
        return total;
    }
}

Result<SmartFeatures> SmartFeatures::parse(const std::string& text){
    if (text == "classic") return classic();
    SmartFeatures f;
    for (const std::string& part : split(text, ',')){
        if (part.empty()) continue;
        if (part == "noswitch") f.switching = false;
        else if (part == "danger") f.danger = true;
        else if (part == "nodanger") f.danger = false;
        else if (part == "nofakeout") f.fakeout = false;
        else if (part == "nopreview") f.preview = false;
        else if (part == "nospeed") f.speed = false;
        else if (part == "noaware") f.aware = false;
        else if (part == "nolook") f.lookahead = false;
        else if (part == "noplan") f.plan = false;
        else if (part == "noadapt") f.adapt = false;
        else return std::unexpected(Error{ErrorCode::Parse, "unknown smart player feature '" + part + "' (use noswitch, nofakeout, nopreview, nospeed, noaware, nolook, noplan, noadapt, danger, or classic)"});
    }
    return f;
}

Result<std::unique_ptr<SmartPlayer>> SmartPlayer::create(const Dex& dex, const BuildTeam& mine, const BuildTeam& opponent, std::vector<int> bring, SmartFeatures features){
    std::unique_ptr<SmartPlayer> player(new SmartPlayer(dex));
    player->features_ = features;
    player->own_builds_ = mine;
    player->foe_builds_ = opponent;
    for (const Build& b : mine){
        auto mon = make_mon(dex, b);
        if (!mon) return std::unexpected(mon.error());
        player->own_.push_back(std::move(*mon));
    }
    for (const Build& b : opponent){
        auto mon = make_mon(dex, b);
        if (!mon) return std::unexpected(mon.error());
        player->foes_.push_back(std::move(*mon));
    }
    for (int i : bring){
        if (i < 0 || static_cast<size_t>(i) >= mine.size()) return std::unexpected(Error{ErrorCode::Parse, "bring position " + std::to_string(i) + " is outside the team"});
    }
    player->bring_ = std::move(bring);
    return player;
}

void SmartPlayer::new_game(){
    if (features_.adapt){
        foe_brought_.insert(foe_seen_.begin(), foe_seen_.end());
        if (!foe_leads_.empty()) foe_led_ = foe_leads_;
    }
    else foe_turns_ = foe_protects_ = foe_switches_ = 0;
    foe_seen_.clear();
    foe_leads_.clear();
    const auto restore = [&](std::vector<Mon>& mons, const BuildTeam& team){
        for (size_t i = 0; i < mons.size() && i < team.size(); i++){
            if (auto fresh = make_mon(*dex_, team[i])) mons[i] = std::move(*fresh);
        }
    };
    restore(own_, own_builds_);
    restore(foes_, foe_builds_);
    side_.clear();
    weather_.clear();
    terrain_.clear();
    trick_room_ = false;
    tailwind_ = {false, false};
    foe_active_ = {-1, -1};
    own_active_ = {-1, -1};
    last_protect_.clear();
    switched_in_.clear();
    foe_protect_.clear();
    foe_switched_in_.clear();
    turn_ = 0;
}

int SmartPlayer::own_index(const std::string& name) const{
    const SpeciesData* s = dex_->species(name);
    if (!s) return -1;
    for (size_t i = 0; i < own_.size(); i++){
        if (own_[i].species->base_species == s->base_species) return static_cast<int>(i);
    }
    return -1;
}

int SmartPlayer::foe_index(const std::string& name) const{
    const SpeciesData* s = dex_->species(name);
    if (!s) return -1;
    for (size_t i = 0; i < foes_.size(); i++){
        if (foes_[i].species->base_species == s->base_species) return static_cast<int>(i);
    }
    return -1;
}

Mon* SmartPlayer::mon_at(bool own, const std::string& name){
    const int i = own ? own_index(name) : foe_index(name);
    if (i < 0) return nullptr;
    return own ? &own_[static_cast<size_t>(i)] : &foes_[static_cast<size_t>(i)];
}

CalcContext SmartPlayer::context() const{
    CalcContext ctx;
    ctx.weather = weather_;
    ctx.terrain = terrain_;
    return ctx;
}

std::vector<int> SmartPlayer::alive_foe_slots() const{
    std::vector<int> slots;
    for (int s = 0; s < 2; s++){
        const int i = foe_active_[static_cast<size_t>(s)];
        if (i >= 0 && foes_[static_cast<size_t>(i)].hp > 0) slots.push_back(s);
    }
    return slots;
}

void SmartPlayer::observe(const std::vector<std::string>& lines){
    for (const std::string& line : lines){
        if (line.size() < 2 || line[0] != '|') continue;
        const std::vector<std::string> a = split(line, '|');
        if (a.size() < 2) continue;
        const std::string& cmd = a[1];
        const auto arg = [&](size_t i) -> const std::string&{
            static const std::string none;
            return i < a.size() ? a[i] : none;
        };

        if (cmd == "turn"){
            turn_ = std::stoi(arg(2));
            foe_turns_ += static_cast<int>(alive_foe_slots().size());
        }
        else if (cmd == "-weather"){
            weather_ = weather_name(arg(2));
        }
        else if (cmd == "-fieldstart"){
            const std::string id = to_id(arg(2));
            if (id == "movetrickroom"){
                trick_room_ = true;
                trick_room_since_ = turn_;
            }
            const std::string terrain = terrain_name(arg(2));
            if (!terrain.empty()) terrain_ = terrain;
        }
        else if (cmd == "-fieldend"){
            if (to_id(arg(2)) == "movetrickroom") trick_room_ = false;
            if (!terrain_name(arg(2)).empty()) terrain_.clear();
        }
        else if (cmd == "-sidestart" || cmd == "-sideend"){
            if (to_id(arg(3)) == "movetailwind"){
                const bool mine = arg(2).substr(0, 2) == side_;
                tailwind_[mine ? 0 : 1] = cmd == "-sidestart";
                tailwind_since_[mine ? 0 : 1] = turn_;
            }
        }
        else if (cmd == "switch" || cmd == "drag"){
            const Position p = parse_position(arg(2));
            const bool mine = p.side == side_;
            const std::string species = arg(3).substr(0, arg(3).find(','));
            const int index = mine ? own_index(species) : foe_index(species);
            if (index < 0) continue;
            Mon& mon = mine ? own_[static_cast<size_t>(index)] : foes_[static_cast<size_t>(index)];
            mon.boosts = {};
            if (!mine){
                mon.hp = parse_hp(arg(4));
                foe_seen_.insert(index);
                if (turn_ == 0) foe_leads_.insert(index);
                // a switch over a Pokemon still standing was their choice
                else if (cmd == "switch" && foe_active_[static_cast<size_t>(p.slot)] >= 0) foe_switches_++;
            }
            mon.status = parse_status(arg(4));
            (mine ? own_active_ : foe_active_)[static_cast<size_t>(p.slot)] = index;
            (mine ? switched_in_ : foe_switched_in_)[index] = turn_;
        }
        else if (cmd == "-damage" || cmd == "-heal"){
            const Position p = parse_position(arg(2));
            if (p.side == side_) continue;
            if (Mon* mon = mon_at(false, p.name)){
                mon->hp = parse_hp(arg(3));
                if (cmd == "-damage" && !parse_status(arg(3)).empty()) mon->status = parse_status(arg(3));
            }
        }
        else if (cmd == "faint"){
            const Position p = parse_position(arg(2));
            const bool mine = p.side == side_;
            if (Mon* mon = mon_at(mine, p.name)) mon->hp = 0;
            if (!mine) foe_active_[static_cast<size_t>(p.slot)] = -1;
            else own_active_[static_cast<size_t>(p.slot)] = -1;
        }
        else if (cmd == "-status" || cmd == "-curestatus"){
            const Position p = parse_position(arg(2));
            if (Mon* mon = mon_at(p.side == side_, p.name)) mon->status = cmd == "-status" ? arg(3) : "";
        }
        else if (cmd == "-boost" || cmd == "-unboost" || cmd == "-setboost"){
            const Position p = parse_position(arg(2));
            Mon* mon = mon_at(p.side == side_, p.name);
            const int stat = stat_index(arg(3));
            if (!mon || stat < 0) continue;
            int& stage = mon->boosts[static_cast<size_t>(stat)];
            const int amount = std::stoi(arg(4));
            stage = cmd == "-setboost" ? amount : stage + (cmd == "-boost" ? amount : -amount);
            stage = std::clamp(stage, -6, 6);
        }
        else if (cmd == "-clearallboost"){
            for (Mon& m : own_) m.boosts = {};
            for (Mon& m : foes_) m.boosts = {};
        }
        else if (cmd == "-clearboost" || cmd == "-clearnegativeboost"){
            const Position p = parse_position(arg(2));
            if (Mon* mon = mon_at(p.side == side_, p.name)){
                if (cmd == "-clearboost") mon->boosts = {};
                else for (int& stage : mon->boosts) stage = std::max(stage, 0);
            }
        }
        else if (cmd == "-enditem"){
            const Position p = parse_position(arg(2));
            if (Mon* mon = mon_at(p.side == side_, p.name)) mon->item.clear();
        }
        else if (cmd == "-mega"){
            const Position p = parse_position(arg(2));
            if (Mon* mon = mon_at(p.side == side_, p.name)) mega_evolve(*dex_, *mon);
        }
        else if (cmd == "move"){
            const Position p = parse_position(arg(2));
            if (is_protect(to_id(arg(3)))){
                const bool mine = p.side == side_;
                const int index = mine ? own_index(p.name) : foe_index(p.name);
                if (index >= 0) (mine ? last_protect_ : foe_protect_)[index] = turn_;
                if (!mine) foe_protects_++;
            }
        }
    }
}

void SmartPlayer::sync_with(const Request& request){
    if (side_.empty()){
        side_ = request.side_id;
    }
    for (const SidePokemon& p : request.pokemon){
        const int index = own_index(p.species);
        if (index < 0) continue;
        Mon& mon = own_[static_cast<size_t>(index)];
        mon.hp = p.fainted ? 0.0 : p.hp_fraction();
        mon.status = p.status;
        if (!mon.megaed){
            for (size_t s = 1; s < 6; s++) mon.stats[s] = p.stats[s];
            mon.stats[0] = p.max_hp;
        }
    }
    own_active_ = {-1, -1};
    for (size_t i = 0; i < request.pokemon.size() && i < 2; i++){
        if (request.pokemon[i].active && !request.pokemon[i].fainted) own_active_[i] = own_index(request.pokemon[i].species);
    }
}

double SmartPlayer::speed_of(bool own, const Mon& mon) const{
    double speed = boosted_stat(mon, 5);
    if (tailwind_[own ? 0 : 1]) speed *= 2;
    if (mon.status == "par") speed *= 0.5;
    if (features_.aware){
        const std::string& a = mon.ability;
        if ((a == "sandrush" && weather_ == "sand") || (a == "chlorophyll" && weather_ == "sun") || (a == "swiftswim" && weather_ == "rain") || (a == "slushrush" && weather_ == "snow") || (a == "surgesurfer" && terrain_ == "electric")) speed *= 2;
        if (a == "unburden" && mon.item.empty()) speed *= 2;
        if (mon.item == "choicescarf") speed *= 1.5;
    }
    return speed;
}

bool SmartPlayer::moves_before(bool a_own, const Mon& a, const Mon& b) const{
    const double sa = speed_of(a_own, a), sb = speed_of(!a_own, b);
    return trick_room_ ? sa < sb : sa > sb;
}

double SmartPlayer::matchup(const Mon& mon) const{
    double score = 0;
    for (const int s : alive_foe_slots()){
        const Mon& foe = foes_[static_cast<size_t>(foe_active_[static_cast<size_t>(s)])];
        score += std::min(1.0, best_move(*dex_, mon, foe, context()).value) - std::min(1.0, best_move(*dex_, foe, mon, context()).value);
        if (!features_.speed) continue;
        if (moves_before(true, mon, foe)) score += 0.12;
        else if (moves_before(false, foe, mon)) score -= 0.12;
    }
    return score;
}

double SmartPlayer::entry_score(const Mon& mon) const{
    const std::vector<int> foes = alive_foe_slots();
    if (foes.empty()) return 0.3 + 0.2 * mon.hp;
    double potential = 0, incoming = 0, speed = 0;
    for (const int s : foes){
        const Mon& foe = foes_[static_cast<size_t>(foe_active_[static_cast<size_t>(s)])];
        potential = std::max(potential, std::min(1.0, best_move(*dex_, mon, foe, context()).value));
        incoming += std::min(1.0, best_move(*dex_, foe, mon, context()).value);
        if (moves_before(true, mon, foe)) speed += 1;
        else if (moves_before(false, foe, mon)) speed -= 1;
    }
    if (features_.aware && mon.ability == "intimidate"){
        for (const int s : foes){
            const std::string& a = foes_[static_cast<size_t>(foe_active_[static_cast<size_t>(s)])].ability;
            if (a == "defiant" || a == "competitive" || a == "contrary") potential -= 0.3;
        }
    }
    const double arrive = std::min(1.0, 0.6 * incoming);
    return potential + 0.1 * speed - 0.7 * arrive + 0.2 * mon.hp;
}

double SmartPlayer::death_chance(const Mon& me, int my_priority, bool only_faster) const{
    if (only_faster && my_priority > 0) return 0.0;
    double survive = 1.0;
    for (const int s : alive_foe_slots()){
        const Mon& foe = foes_[static_cast<size_t>(foe_active_[static_cast<size_t>(s)])];
        if (only_faster && !moves_before(false, foe, me)) continue;
        const double damage = best_move(*dex_, foe, me, context()).value;
        const double p = damage >= me.hp ? 0.8 : damage >= 0.75 * me.hp ? 0.35 : 0.0;
        survive *= 1.0 - 0.6 * p;
    }
    return 1.0 - survive;
}

bool SmartPlayer::just_arrived(int own_index) const{
    const auto it = switched_in_.find(own_index);
    if (it == switched_in_.end()) return turn_ <= 1;
    return turn_ - it->second <= 1;
}

std::optional<std::string> SmartPlayer::consider_switch(const Request& request, size_t slot, double stay_value, std::vector<bool>& taken) const{
    if (!features_.switching || std::any_of(taken.begin(), taken.end(), [](bool t){ return t; })) return std::nullopt;
    if (!request.active[slot] || request.active[slot]->trapped) return std::nullopt;
    const int index = own_active_[slot];
    if (index < 0 || just_arrived(index) || alive_foe_slots().empty()) return std::nullopt;
    const Mon& me = own_[static_cast<size_t>(index)];

    int boosts = 0;
    for (int stage : me.boosts) boosts += std::max(0, stage);
    const double danger = death_chance(me, 0, false);
    const double stay = stay_value * (1.0 - 0.6 * danger) - 0.35 * danger + 0.08 * boosts;

    int best = -1;
    double best_score = -1e9;
    for (size_t j = 0; j < request.pokemon.size(); j++){
        const SidePokemon& p = request.pokemon[j];
        if (p.active || p.fainted || taken[j]) continue;
        const int bench = own_index(p.species);
        if (bench < 0) continue;
        const double score = entry_score(own_[static_cast<size_t>(bench)]) - 0.25;
        if (score > best_score){
            best_score = score;
            best = static_cast<int>(j);
        }
    }
    if (best < 0 || best_score < 0.1 || best_score < stay + 0.2) return std::nullopt;
    taken[static_cast<size_t>(best)] = true;
    return "switch " + std::to_string(best + 1);
}

std::string SmartPlayer::choose(const Request& request){
    sync_with(request);
    if (request.team_preview) return choose_team(request);
    if (request.needs_switch()) return choose_switches(request);
    return choose_moves(request);
}

std::string SmartPlayer::choose_team(const Request& request){
    std::vector<int> order;
    if (!bring_.empty()){
        for (int i : bring_) order.push_back(i);
    }
    else if (!features_.preview){
        std::vector<std::pair<double, int>> scored;
        for (size_t i = 0; i < own_.size(); i++){
            double score = 0;
            for (const Mon& foe : foes_){
                score += std::min(1.0, best_move(*dex_, own_[i], foe, context()).value) - std::min(1.0, best_move(*dex_, foe, own_[i], context()).value);
            }
            if (dex_->mega_forme(*own_[i].species, own_[i].item)) score += 0.15;
            scored.emplace_back(-score, static_cast<int>(i));
        }
        std::sort(scored.begin(), scored.end());
        for (size_t i = 0; i < scored.size() && i < 4; i++) order.push_back(scored[i].second);
    }
    else{
        // Same ranking as the classic preview (damage dealt minus damage taken against their whole
        // team, plus a little for a Mega), then the four are chosen to also cover every foe
        const size_t n = own_.size(), f = foes_.size();
        std::vector<std::vector<double>> advantage(n, std::vector<double>(f, 0.0));
        std::vector<double> strength(n, 0.0);
        for (size_t i = 0; i < n; i++){
            for (size_t j = 0; j < f; j++){
                advantage[i][j] = std::min(1.0, best_move(*dex_, own_[i], foes_[j], context()).value) - std::min(1.0, best_move(*dex_, foes_[j], own_[i], context()).value);
                strength[i] += advantage[i][j];
            }
            if (dex_->mega_forme(*own_[i].species, own_[i].item)) strength[i] += 0.15;
        }

        const size_t take = std::min<size_t>(4, n);
        // later games: the ones they brought count for more, and our leads answer their last leads
        std::vector<double> weight(f, 1.0);
        if (!foe_brought_.empty()){
            for (size_t j = 0; j < f; j++) weight[j] = foe_brought_.contains(static_cast<int>(j)) ? 1.0 : 0.35;
            std::fill(strength.begin(), strength.end(), 0.0);
            for (size_t i = 0; i < n; i++){
                for (size_t j = 0; j < f; j++) strength[i] += weight[j] * advantage[i][j];
                if (dex_->mega_forme(*own_[i].species, own_[i].item)) strength[i] += 0.15;
            }
        }
        std::vector<size_t> best_group, group(take);
        double best_score = -1e9;
        const auto search = [&](auto&& self, size_t start, size_t depth) -> void{
            if (depth == take){
                double score = 0;
                for (size_t i : group) score += strength[i];
                for (size_t j = 0; j < f; j++){
                    double top = -1e9;
                    for (size_t i : group) top = std::max(top, advantage[i][j]);
                    score += 0.3 * weight[j] * top;
                }
                if (score > best_score){
                    best_score = score;
                    best_group = group;
                }
                return;
            }
            for (size_t i = start; i < n; i++){
                group[depth] = i;
                self(self, i + 1, depth + 1);
            }
        };
        search(search, 0, 0);

        const auto lead_score = [&](size_t i){
            if (foe_led_.empty()) return strength[i];
            double score = 0;
            for (int j : foe_led_) score += advantage[i][static_cast<size_t>(j)];
            return score;
        };
        std::stable_sort(best_group.begin(), best_group.end(), [&](size_t a, size_t b){ return lead_score(a) > lead_score(b); });
        for (size_t i : best_group) order.push_back(static_cast<int>(i));
    }

    // `order` is positions in our team; the request lists the Pokemon in the order the engine holds them
    std::string choice = "team ";
    for (int position : order){
        for (size_t slot = 0; slot < request.pokemon.size(); slot++){
            if (own_index(request.pokemon[slot].species) == position){
                choice += std::to_string(slot + 1);
                break;
            }
        }
    }
    return choice;
}

std::string SmartPlayer::choose_switches(const Request& request){
    std::string choice;
    std::vector<bool> taken(request.pokemon.size(), false);
    for (bool must : request.force_switch){
        if (!choice.empty()) choice += ", ";
        if (!must){
            choice += "pass";
            continue;
        }
        int best = -1;
        double best_score = -1e9;
        for (size_t j = 0; j < request.pokemon.size(); j++){
            const SidePokemon& p = request.pokemon[j];
            if (p.active || p.fainted || taken[j]) continue;
            const int index = own_index(p.species);
            if (index < 0) continue;
            const Mon& candidate = own_[static_cast<size_t>(index)];
            const double score = features_.speed ? entry_score(candidate) : matchup(candidate) + 0.2 * p.hp_fraction();
            if (score > best_score){
                best_score = score;
                best = static_cast<int>(j);
            }
        }
        if (best < 0) choice += "pass";
        else{
            taken[static_cast<size_t>(best)] = true;
            choice += "switch " + std::to_string(best + 1);
        }
    }
    return choice;
}

double SmartPlayer::average_speed(bool own, const Request& request) const{
    double total = 0;
    int count = 0;
    if (own){
        for (size_t i = 0; i < request.pokemon.size() && i < 2; i++){
            const int index = own_active_[i];
            if (index < 0) continue;
            total += speed_of(true, own_[static_cast<size_t>(index)]);
            count++;
        }
    }
    else{
        for (const int s : alive_foe_slots()){
            total += speed_of(false, foes_[static_cast<size_t>(foe_active_[static_cast<size_t>(s)])]);
            count++;
        }
    }
    return count == 0 ? 0 : total / count;
}

// Worth what it flips: each of our living Pokemon against each living foe it is slower than now
// and would outrun with doubled Speed
double SmartPlayer::tailwind_value(const Request& request) const{
    int flips = 0, pairs = 0;
    for (const SidePokemon& p : request.pokemon){
        const int index = own_index(p.species);
        if (index < 0 || p.fainted) continue;
        const double speed = speed_of(true, own_[static_cast<size_t>(index)]);
        for (const Mon& foe : foes_){
            if (foe.hp <= 0) continue;
            const double theirs = speed_of(false, foe);
            pairs++;
            if (speed <= theirs && 2 * speed > theirs) flips++;
        }
    }
    return pairs == 0 ? 0.0 : 0.1 + 1.2 * flips / pairs;
}

double SmartPlayer::protect_value(const Mon& me, size_t slot) const{
    double threat = 0;
    for (const int s : alive_foe_slots()){
        const Mon& foe = foes_[static_cast<size_t>(foe_active_[static_cast<size_t>(s)])];
        threat += 0.5 * std::min(me.hp, best_move(*dex_, foe, me, context()).value);
    }
    double value = 0.9 * threat;

    const int index = own_active_[slot];
    if (features_.danger) value += 0.35 * death_chance(me, 0, false);
    if (just_arrived(index)){
        for (const int s : alive_foe_slots()){
            const Mon& foe = foes_[static_cast<size_t>(foe_active_[static_cast<size_t>(s)])];
            if (std::find(foe.moves.begin(), foe.moves.end(), "fakeout") != foe.moves.end()){
                value += 0.3;
                break;
            }
        }
    }
    const auto last = last_protect_.find(index);
    if (last != last_protect_.end() && turn_ - last->second <= 1) value *= 0.05;
    return value;
}

double SmartPlayer::attack_value(const Mon& me, const MoveData& move, size_t slot, const Request& request, std::array<double, 2>& committed, int& target) const{
    const CalcContext base = context();
    const std::vector<int> foes = alive_foe_slots();
    if (foes.empty()) return 0.0;
    if (features_.fakeout && (move.id == "fakeout" || move.id == "firstimpression") && !just_arrived(own_active_[slot])) return -1.0;

    const auto value_on = [&](int s, bool spread) -> std::pair<double, double>{
        const Mon& foe = foes_[static_cast<size_t>(foe_active_[static_cast<size_t>(s)])];
        CalcContext ctx = base;
        ctx.spread = spread;
        const Damage d = calc_damage(*dex_, me, foe, move, ctx);
        if (d.immune) return {0.0, 0.0};
        const double hits = move_hits(move);
        const double accuracy = move_accuracy(move, me);
        const double expected = d.avg * hits * accuracy;
        const double remaining = std::max(0.0, foe.hp - committed[static_cast<size_t>(s)]);
        const double low = d.min * hits, high = d.max * hits;
        const double ko = remaining <= 0 ? 0.0 : low >= remaining ? 1.0 : high < remaining ? 0.0 : (high - remaining) / (high - low + 1e-9);
        return {std::min(expected, remaining) + kKoBonus * ko * accuracy, expected};
    };

    double value = 0;
    if (move.target == "allAdjacentFoes" || move.target == "allAdjacent"){
        for (const int s : foes){
            const auto [v, e] = value_on(s, true);
            value += v;
            committed[static_cast<size_t>(s)] += e;
        }
        if (move.target == "allAdjacent"){
            const size_t ally = slot ^ 1;
            const int index = ally < 2 ? own_active_[ally] : -1;
            if (index >= 0 && own_[static_cast<size_t>(index)].hp > 0){
                CalcContext ctx = base;
                ctx.spread = true;
                const Mon& friend_mon = own_[static_cast<size_t>(index)];
                const double harm = std::min(friend_mon.hp, calc_damage(*dex_, me, friend_mon, move, ctx).avg * move_accuracy(move, me));
                value -= kAllyPenalty * harm;
            }
        }
        target = 0;
    }
    else{
        int best_slot = foes.front();
        double best = -1e9, best_expected = 0;
        for (const int s : foes){
            const auto [v, e] = value_on(s, false);
            if (v > best){
                best = v;
                best_expected = e;
                best_slot = s;
            }
        }
        value = best;
        committed[static_cast<size_t>(best_slot)] += best_expected;
        target = best_slot + 1;
    }

    if (move.id == "fakeout") value += kFakeOutBonus * move_accuracy(move, me);
    if (move.id == "suckerpunch") value *= 0.6;
    if (move.priority > 0) value += 0.05;
    if (move.recoil_num > 0) value -= 0.4 * value * move.recoil_num / move.recoil_den * 0.5;
    for (int stage : move.self_boosts) if (stage < 0) value -= 0.04 * -stage;
    if (move.self_destruct) value -= 0.7;
    if (needs_recharge(move.id)) value *= 0.55;
    if (is_two_turn(move.id) && !(move.id == "electroshot" && weather_ == "rain") && !(move.id == "solarbeam" && weather_ == "sun")) value *= 0.55;
    if (!move.self_switch.empty()) value += 0.05;
    (void)request;
    return value;
}

double SmartPlayer::support_value(const Mon& me, const MoveData& move, size_t slot, const Request& request, int& target) const{
    const std::vector<int> foes = alive_foe_slots();
    const size_t ally_slot = slot ^ 1;
    const int ally_index = ally_slot < 2 ? own_active_[ally_slot] : -1;
    const bool ally_alive = ally_index >= 0 && own_[static_cast<size_t>(ally_index)].hp > 0;

    if (is_protect(move.id)) return protect_value(me, slot);

    if (move.id == "tailwind") return tailwind_[0] ? 0.0 : features_.aware ? tailwind_value(request) : 0.75;
    if (features_.aware && move.id == "partingshot"){
        // worthless into Good as Gold, and it feeds Defiant, Competitive and Contrary
        double value = -0.2;
        target = foes.empty() ? 1 : foes.front() + 1;
        for (const int s : foes){
            const std::string& a = foes_[static_cast<size_t>(foe_active_[static_cast<size_t>(s)])].ability;
            if (a == "goodasgold" || a == "defiant" || a == "competitive" || a == "contrary" || a == "clearbody") continue;
            value = 0.35;
            target = s + 1;
        }
        return value;
    }
    if (move.id == "trickroom"){
        const double mine = average_speed(true, request), theirs = average_speed(false, request);
        const bool behind = mine < theirs;
        return (behind && !trick_room_) || (!behind && trick_room_) ? 0.8 : 0.0;
    }
    if (move.id == "followme" || move.id == "ragepowder") return ally_alive && own_[static_cast<size_t>(ally_index)].hp > 0.4 ? 0.45 : 0.1;
    if (move.id == "helpinghand"){
        if (!ally_alive) return 0.0;
        target = -static_cast<int>(ally_slot + 1);
        const Mon& friend_mon = own_[static_cast<size_t>(ally_index)];
        double strongest = 0;
        for (const int s : foes) strongest = std::max(strongest, best_move(*dex_, friend_mon, foes_[static_cast<size_t>(foe_active_[static_cast<size_t>(s)])], context()).value);
        return strongest > 0.3 ? 0.4 : 0.2;
    }
    if (move.id == "wideguard" || move.id == "quickguard"){
        bool relevant = false;
        for (const int s : foes){
            for (const std::string& id : foes_[static_cast<size_t>(foe_active_[static_cast<size_t>(s)])].moves){
                const MoveData* m = dex_->move(id);
                if (!m) continue;
                if (move.id == "wideguard" && m->category != Category::Status && m->hits_all_foes()) relevant = true;
                if (move.id == "quickguard" && m->priority > 0 && m->category != Category::Status) relevant = true;
            }
        }
        return relevant ? 0.4 : 0.0;
    }
    if (move.id == "taunt"){
        target = foes.empty() ? 1 : foes.front() + 1;
        for (const int s : foes){
            for (const std::string& id : foes_[static_cast<size_t>(foe_active_[static_cast<size_t>(s)])].moves){
                if (in(id, {"tailwind", "trickroom", "followme", "ragepowder", "helpinghand"})){
                    target = s + 1;
                    return 0.45;
                }
            }
        }
        return 0.2;
    }

    if (move.heal_num > 0 && (move.target == "self")){
        return me.hp < 0.6 ? (1.0 - me.hp) * 0.9 : 0.0;
    }
    if (!move.weather.empty()){
        return weather_name(move.weather) == weather_ ? 0.0 : 0.25;
    }
    if (!move.terrain.empty()){
        return terrain_name("move" + move.terrain) == terrain_ ? 0.0 : 0.2;
    }

    if (move.target == "self"){
        int gain = 0;
        for (size_t i = 1; i < 6; i++){
            if (move.boosts[i] > 0 && me.boosts[i] < 4) gain += move.boosts[i];
        }
        if (gain > 0){
            double risk = 0;
            for (const int s : foes) risk += best_move(*dex_, foes_[static_cast<size_t>(foe_active_[static_cast<size_t>(s)])], me, context()).value;
            return std::min(0.7, 0.25 * gain) * (risk > 0.6 * std::max(0.1, me.hp) ? 0.4 : 1.0);
        }
        return kDefaultStatus;
    }

    if (!move.status.empty() && !foes.empty()){
        double best = 0;
        for (const int s : foes){
            const Mon& foe = foes_[static_cast<size_t>(foe_active_[static_cast<size_t>(s)])];
            if (!foe.status.empty()) continue;
            if (move.status == "par" && foe.has_type("Electric")) continue;
            if (move.status == "brn" && foe.has_type("Fire")) continue;
            if ((move.status == "psn" || move.status == "tox") && (foe.has_type("Poison") || foe.has_type("Steel"))) continue;
            const double base = move.status == "slp" ? 0.45 : move.status == "psn" || move.status == "tox" ? 0.15 : 0.3;
            if (base * move_accuracy(move, me) > best){
                best = base * move_accuracy(move, me);
                target = s + 1;
            }
        }
        return best;
    }

    if (move.target == "normal" || move.target == "any" || move.target == "adjacentFoe"){
        target = foes.empty() ? 1 : foes.front() + 1;
    }
    return kDefaultStatus;
}

SmartPlayer::SlotChoice SmartPlayer::choose_slot(const Request& request, size_t slot, std::array<double, 2>& committed){
    const ActiveSlot& active = *request.active[slot];
    const int own_idx = own_active_[slot];
    if (own_idx < 0 || active.moves.empty()) return {"move 1", 0.0, 0, false};
    const Mon& me = own_[static_cast<size_t>(own_idx)];

    SlotChoice best{"move 1", -1e9, 0, false};
    std::array<double, 2> best_committed = committed;
    for (size_t j = 0; j < active.moves.size(); j++){
        const MoveOption& option = active.moves[j];
        if (option.disabled) continue;
        const MoveData* move = dex_->move(option.id);
        if (!move) continue;

        std::array<double, 2> trial = committed;
        int target = 0;
        double value = move->category == Category::Status ? support_value(me, *move, slot, request, target) : attack_value(me, *move, slot, request, trial, target);
        if (features_.danger && move->category != Category::Status && value > 0) value *= 1.0 - 0.65 * death_chance(me, move->priority, true);

        std::string text = "move " + std::to_string(j + 1);
        if (request.active.size() > 1){
            const std::string& kind = option.target;
            if (kind == "normal" || kind == "any" || kind == "adjacentFoe") text += " " + std::to_string(target > 0 ? target : 1);
            else if (kind == "adjacentAlly"){
                const size_t ally = slot ^ 1;
                text += " -" + std::to_string(ally + 1);
            }
            else if (kind == "adjacentAllyOrSelf"){
                text += " " + std::string(target < 0 ? "" : "-") + std::to_string(target < 0 ? target : static_cast<int>(slot) + 1);
            }
        }
        if (value > best.value){
            best = {text, value, 0, false};
            best_committed = trial;
        }
    }
    committed = best_committed;
    if (active.can_mega){
        const SpeciesData* forme = dex_->mega_forme(*me.species, me.item);
        if (forme){
            best.can_mega = true;
            best.mega_gain = base_stat_total(*forme) - base_stat_total(*me.species);
        }
    }
    return best;
}

std::string SmartPlayer::choose_moves(const Request& request){
    if (features_.lookahead && !alive_foe_slots().empty()) return search_moves(request);
    std::vector<SlotChoice> choices;
    std::array<double, 2> committed{0, 0};
    std::vector<bool> taken(request.pokemon.size(), false);
    for (size_t i = 0; i < request.active.size(); i++){
        const bool dead = i >= request.pokemon.size() || request.pokemon[i].fainted || request.pokemon[i].commanding;
        if (dead || !request.active[i]){
            choices.push_back({"pass", 0, 0, false});
            continue;
        }
        std::array<double, 2> trial = committed;
        const SlotChoice stay = choose_slot(request, i, trial);
        if (const auto swap = consider_switch(request, i, stay.value, taken)){
            choices.push_back({*swap, 0, 0, false});
            continue;
        }
        committed = trial;
        choices.push_back(stay);
    }

    int mega_slot = -1;
    for (size_t i = 0; i < choices.size(); i++){
        if (choices[i].can_mega && (mega_slot < 0 || choices[i].mega_gain > choices[static_cast<size_t>(mega_slot)].mega_gain)) mega_slot = static_cast<int>(i);
    }

    std::string choice;
    for (size_t i = 0; i < choices.size(); i++){
        if (i > 0) choice += ", ";
        choice += choices[i].text;
        if (static_cast<int>(i) == mega_slot) choice += " mega";
    }
    return choice;
}
