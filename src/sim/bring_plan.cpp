#include "sim/bring_plan.hpp"

#include <algorithm>

#include "sim/calc.hpp"
#include "sim/mon.hpp"

BringPlan rank_brings(const Dex& dex, const BuildTeam& mine, const BuildTeam& theirs){
    BringPlan plan;
    std::vector<Mon> own, foes;
    for (const Build& b : mine){
        auto m = make_mon(dex, b);
        if (m) own.push_back(std::move(*m));
    }
    for (const Build& b : theirs){
        auto m = make_mon(dex, b);
        if (m) foes.push_back(std::move(*m));
    }

    const size_t n = own.size(), f = foes.size();
    plan.advantage.assign(n, std::vector<double>(f, 0.0));
    std::vector<double> strength(n, 0.0);
    for (size_t i = 0; i < n; i++){
        for (size_t j = 0; j < f; j++){
            plan.advantage[i][j] = std::min(1.0, best_move(dex, own[i], foes[j]).value) - std::min(1.0, best_move(dex, foes[j], own[i]).value);
            strength[i] += plan.advantage[i][j];
        }
        if (dex.mega_forme(*own[i].species, own[i].item)) strength[i] += 0.15;
    }

    const size_t take = std::min<size_t>(4, n);
    std::vector<size_t> group(take);
    const auto build = [&](auto&& self, size_t start, size_t depth) -> void{
        if (depth == take){
            BringOption option;
            for (size_t i : group) option.score += strength[i];
            for (size_t j = 0; j < f; j++){
                double top = -1e9;
                for (size_t i : group) top = std::max(top, plan.advantage[i][j]);
                option.score += 0.3 * top;
            }
            std::vector<size_t> sorted = group;
            std::stable_sort(sorted.begin(), sorted.end(), [&](size_t a, size_t b){ return strength[a] > strength[b]; });
            for (size_t i : sorted) option.order.push_back(static_cast<int>(i));
            plan.options.push_back(std::move(option));
            return;
        }
        for (size_t i = start; i < n; i++){
            group[depth] = i;
            self(self, i + 1, depth + 1);
        }
    };
    build(build, 0, 0);

    std::stable_sort(plan.options.begin(), plan.options.end(), [](const BringOption& a, const BringOption& b){ return a.score > b.score; });
    return plan;
}
