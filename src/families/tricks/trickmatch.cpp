#include "families/tricks/trickmatch.hpp"

namespace ct::tricks {

Action TrickMatch::searchBest(int seat, const std::vector<Action>& cands, int sims, tabletop::Rng& rng) const {
    if (cands.empty()) return {};
    if (cands.size() == 1) return cands[0];
    // A quiet base copy without the history and log, so copies are cheap.
    auto baseM = clone();
    auto* base = static_cast<TrickMatch*>(baseM.get());
    base->history_.clear();
    base->log_.clear();
    base->quiet_ = true;
    std::vector<long long> total(cands.size(), 0);
    for (int k = 0; k < sims; ++k) {
        auto sampleM = base->clone();
        auto* sample = static_cast<TrickMatch*>(sampleM.get());
        sample->hideFrom(seat, rng);
        for (size_t i = 0; i < cands.size(); ++i) {
            auto simM = sample->clone();
            auto* sim = static_cast<TrickMatch*>(simM.get());
            if (!sim->isLegal(cands[i])) {
                total[i] -= 1000000;
                continue;
            }
            const int hands = sim->handsDone_;
            sim->doApply(cands[i]);
            int guard = 0;
            while (sim->handsDone_ == hands && ++guard < 600) {
                const auto w = sim->waitingOn();
                if (w.empty()) break;
                const Action a = sim->normalAction(w[0], rng);
                if (!sim->isLegal(a)) break;
                sim->doApply(a);
            }
            if (sim->handsDone_ != hands) total[i] += sim->handValue(seat);
        }
    }
    size_t best = 0;
    for (size_t i = 1; i < cands.size(); ++i)
        if (total[i] > total[best]) best = i;
    return cands[best];
}

Mask TrickMatch::unseenBy(int seat, Mask deck, Mask known) const {
    Mask m = deck & ~played_ & ~known;
    if (seat >= 0 && seat < static_cast<int>(hands_.size())) m &= ~maskOf(hands_[static_cast<size_t>(seat)]);
    for (const Play& p : trick_) m &= ~bit(p.second);
    return m;
}

std::string TrickMatch::listCards(const std::vector<Card>& cs) {
    std::string s;
    for (size_t i = 0; i < cs.size(); ++i) s += (i ? (i + 1 == cs.size() ? " and " : ", ") : "") + cardName(cs[i]);
    return s;
}

std::string pairName(const Match& m, int a, int b) { return m.seatName(a) + " and " + m.seatName(b); }

} // namespace ct::tricks
