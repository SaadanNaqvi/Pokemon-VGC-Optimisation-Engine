#include "common/battle_builder.hpp"

#include <algorithm>

using namespace battle_text;

BattleBuilder::BattleBuilder(std::string_view id, std::string_view format){
    out_.id = std::string(id);
    out_.format = std::string(format);
}

void BattleBuilder::feed(std::string_view line){
    if (line.size() < 2 || line[0] != '|') return;

    const LogLine l(line);
    const auto it = handlers().find(l.type());
    if (it != handlers().end()) (this->*(it->second))(l);
}

Result<BattleEntry> BattleBuilder::finish() &&{
    if (out_.team1.empty() || out_.team2.empty()){
        return std::unexpected(Error{ErrorCode::Format, "no teams found in replay"});
    }
    return std::move(out_);
}

auto BattleBuilder::handlers() -> const std::unordered_map<std::string_view, Handler>&{
    static const std::unordered_map<std::string_view, Handler> table = {
        {"uhtml", &BattleBuilder::on_uhtml},
        {"player", &BattleBuilder::on_player},
        {"poke", &BattleBuilder::on_poke},
        {"showteam", &BattleBuilder::on_showteam},
        {"turn", &BattleBuilder::on_turn},
        {"switch", &BattleBuilder::on_switch},
        {"drag", &BattleBuilder::on_switch},
        {"move", &BattleBuilder::on_move},
        {"faint", &BattleBuilder::on_faint},
        {"-mega", &BattleBuilder::on_mega},
        {"win", &BattleBuilder::on_win},
    };
    return table;
}

std::string BattleBuilder::key_of(std::string_view ident){
    std::string key(side_of(ident));
    key += nick_of(ident);
    return key;
}

Team* BattleBuilder::team_for(std::string_view side){
    if (side == "p1") return &out_.team1;
    if (side == "p2") return &out_.team2;
    return nullptr;
}

Team* BattleBuilder::preview_for(std::string_view side){
    if (side == "p1") return &preview1_;
    if (side == "p2") return &preview2_;
    return nullptr;
}

std::string BattleBuilder::resolve(std::string_view ident) const{
    if (ident.size() < 4) return "";
    const auto it = display_.find(key_of(ident));
    return it != display_.end() ? it->second : std::string(nick_of(ident));
}

void BattleBuilder::adopt_previews(){
    if (out_.team1.empty()) out_.team1 = preview1_;
    if (out_.team2.empty()) out_.team2 = preview2_;
}

void BattleBuilder::push_event(std::string_view event, std::string_view player, std::string pokemon, std::string move, std::string target){
    BattleEvent e;
    e.turn = turn_;
    e.player = std::string(player);
    e.pokemon = std::move(pokemon);
    e.event = std::string(event);
    e.move = std::move(move);
    e.target = std::move(target);
    out_.events.push_back(std::move(e));
}

void BattleBuilder::push_ident_event(std::string_view event, const LogLine& l){
    const std::string_view ident = l.field(2);
    if (ident.size() < 4) return;
    push_event(event, side_of(ident), resolve(ident));
}

void BattleBuilder::on_uhtml(const LogLine& l){
    if (l.field(2) != "bestof") return;
    const size_t p = l.raw().find("Game ");
    out_.game_number = p == std::string_view::npos ? 0 : to_int(l.raw().substr(p + 5));

    constexpr std::string_view kHref = "href=\"/";
    const size_t h = l.raw().find(kHref);
    if (h == std::string_view::npos) return;
    const size_t start = h + kHref.size();
    const size_t end = l.raw().find('"', start);
    if (end != std::string_view::npos) out_.series_id = std::string(l.raw().substr(start, end - start));
}

void BattleBuilder::on_player(const LogLine& l){
    const std::string_view side = l.field(2);
    const std::string name(l.field(3));
    if (name.empty()) return; // Showdown re-sends a blank |player| when someone leaves
    const int rating = to_int(l.field(5));
    if (side == "p1"){ out_.player1 = name; out_.rating1 = rating; }
    if (side == "p2"){ out_.player2 = name; out_.rating2 = rating; }
}

void BattleBuilder::on_poke(const LogLine& l){
    Team* preview = preview_for(l.field(2));
    if (!preview) return;

    preview->emplace_back(std::string(species_of(l.field(3))));
}

void BattleBuilder::on_showteam(const LogLine& l){
    const std::string_view side = l.field(2);
    Team* team = team_for(side);
    if (!team) return;

    // the packed team contains '|' itself, so take everything after the third one
    const size_t start = std::string_view("|showteam|").size() + side.size() + 1;
    if (l.raw().size() <= start) return;

    *team = parse_team(l.raw().substr(start));
    (side == "p1" ? out_.sheet1 : out_.sheet2) = true;
}

void BattleBuilder::on_turn(const LogLine& l){
    turn_ = to_int(l.field(2));
    out_.turns = std::max(out_.turns, turn_);
}

void BattleBuilder::on_switch(const LogLine& l){
    const std::string_view ident = l.field(2);
    if (ident.size() < 4) return;

    adopt_previews();
    Team* team = team_for(side_of(ident));
    if (!team) return;

    const std::string key = key_of(ident);
    const std::string species(species_of(l.field(3)));

    auto slot = slot_.find(key);
    if (slot == slot_.end()){
        if (const auto i = claim_slot(*team, species, turn_ == 0)) slot = slot_.emplace(key, *i).first;
    }

    const bool known = slot != slot_.end() && slot->second < team->size();
    display_[key] = known ? (*team)[slot->second].name() : species;

    push_event("switch", side_of(ident), display_[key]);
}

void BattleBuilder::on_move(const LogLine& l){
    for (size_t i = 5; i < l.size(); i++){
        if (l.field(i).starts_with("[from]")) return; // Dancer, Magic Bounce, ...
    }

    const std::string_view ident = l.field(2);
    if (ident.size() < 4) return;

    push_event("move", side_of(ident), resolve(ident), std::string(l.field(3)), resolve(l.field(4)));
}

void BattleBuilder::on_faint(const LogLine& l){
    push_ident_event("faint", l);
}

void BattleBuilder::on_mega(const LogLine& l){
    push_ident_event("mega", l);
}

void BattleBuilder::on_win(const LogLine& l){
    out_.winner = std::string(l.field(2));
}
