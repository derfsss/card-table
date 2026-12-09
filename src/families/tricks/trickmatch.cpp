#include "families/tricks/trickmatch.hpp"

#include <algorithm>
#include <bit>

#include "cards/table.hpp"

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
        // Later deals come from the match's generator: a guess, not the real one.
        sample->rng_.reseed(rng.next());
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

void TrickMatch::noteFollow(int seat, Card c, const TrickRules& r) {
    if (trick_.empty() || seat < 0) return;
    if (voids_.size() < hands_.size()) voids_.resize(hands_.size(), 0);
    const int led = r.suit(trick_.front().second);
    if (led >= 0 && r.suit(c) != led) voids_[static_cast<size_t>(seat)] |= 1 << (led & 3);
}

void TrickMatch::shuffleHidden(std::vector<std::vector<Card*>>& slots, const TrickRules& r, tabletop::Rng& rng) const {
    std::vector<Card*> all;
    std::vector<Card> pool;
    for (auto& v : slots)
        for (Card* p : v) {
            all.push_back(p);
            pool.push_back(*p);
        }
    // A few tries at a deal that keeps every known void, filling the most
    // constrained seats first; otherwise a plain shuffle.
    const size_t n = slots.size();
    for (int attempt = 0; attempt < 20; ++attempt) {
        rng.shuffle(pool);
        std::vector<Card> left = pool;
        std::vector<std::vector<Card>> got(n);
        std::vector<size_t> order(n);
        for (size_t i = 0; i < n; ++i) order[i] = i;
        auto voidsOf = [&](size_t s) { return s < voids_.size() ? voids_[s] : 0; };
        std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
            return std::popcount(static_cast<unsigned>(voidsOf(a))) > std::popcount(static_cast<unsigned>(voidsOf(b)));
        });
        bool ok = true;
        for (size_t s : order) {
            const int vd = voidsOf(s);
            for (size_t k = 0; k < slots[s].size(); ++k) {
                size_t pick = left.size();
                for (size_t i = 0; i < left.size(); ++i) {
                    const int su = r.suit(left[i]);
                    if (su < 0 || !(vd & (1 << (su & 3)))) {
                        pick = i;
                        break;
                    }
                }
                if (pick == left.size()) {
                    ok = false;
                    break;
                }
                got[s].push_back(left[pick]);
                left.erase(left.begin() + static_cast<long>(pick));
            }
            if (!ok) break;
        }
        if (ok) {
            for (size_t s = 0; s < n; ++s)
                for (size_t k = 0; k < slots[s].size(); ++k) *slots[s][k] = got[s][k];
            return;
        }
    }
    shuffleSlots(all, rng);
}

std::vector<int> TrickMatch::teamStandings(int winner) const {
    std::vector<int> out;
    for (int t : {winner, 1 - winner}) {
        const int a = t, b = t + 2;
        if (gameTricks_[static_cast<size_t>(b)] > gameTricks_[static_cast<size_t>(a)]) out.insert(out.end(), {b, a});
        else out.insert(out.end(), {a, b});
    }
    return out;
}

std::string TrickMatch::suitWord(int suit) {
    switch (suit) {
    case kClubs: return "clubs";
    case kDiamonds: return "diamonds";
    case kHearts: return "hearts";
    case kSpades: return "spades";
    default: return "no suit";
    }
}

std::string TrickMatch::playHelp(int seat, const std::vector<Card>& legal, const TrickRules& r, int partner,
                                 int want) const {
    const auto& hand = hands_[static_cast<size_t>(seat)];
    const std::string trumpText =
        r.trump >= 0 ? std::string(suitName(r.trump)) + " are trumps: any trump beats every card of the other suits."
                     : "There are no trumps this hand: only the suit led can win.";
    if (trick_.empty()) {
        std::string t = "You lead to this trick: play any card";
        if (legal.size() < hand.size()) t += " that isn't greyed out";
        t += ". The others must follow your suit if they can. " + trumpText;
        if (want > 0)
            t += " Rule of thumb: lead an Ace or another card nobody can beat to win a trick, or lead low from a long "
                 "suit and let your high cards win later.";
        else
            t += " Rule of thumb: you don't want tricks now, so lead a low card that someone else will beat.";
        return t;
    }
    const Card led = trick_.front().second;
    const int suit = r.suit(led);
    const Play win = trick_[static_cast<size_t>(winningIndex(trick_, r))];
    std::string t = seatName(trick_.front().first) + " led the " + cardName(led) + ". ";
    if (hasSuit(hand, suit, r)) {
        t += "You have " + suitWord(suit) + ", so you must play one (the other cards are greyed out). ";
    } else {
        t += "You have no " + suitWord(suit) + ", so you may play any card";
        t += r.trump >= 0 && hasSuit(hand, r.trump, r) ? ": a trump wins the trick unless someone plays a higher trump, "
                                                         "or throw away a card you don't need. "
                                                       : ": throw away a card you don't need. ";
    }
    t += "The " + cardName(win.second) + " (" + seatName(win.first) + ") is winning so far";
    t += win.first == partner ? ", and that is your partner. " : ". ";
    if (want > 0) {
        if (win.first == partner)
            t += "Rule of thumb: when your partner is winning, play a low card and keep your good cards.";
        else
            t += "Rule of thumb: win it as cheaply as you can (the lowest card that beats it), or play your lowest "
                 "card if you can't win.";
    } else {
        t += "Rule of thumb: you don't want this trick, so play a card lower than the winning one if you can.";
    }
    return t;
}

void addCentreRow(Scene& sc, int viewer, int seats, const std::vector<Play>& plays, int glowSeat) {
    const int view = viewer < 0 ? 0 : viewer;
    for (const Play& p : plays) {
        const int rel = ((p.first - view) % seats + seats) % seats;
        Zone z;
        z.id = kZoneCentre + p.first;
        z.lay = Lay::Pile;
        if (rel == 0) {
            z.x = kScreenW / 2 - kCardW / 2;
            z.y = 345;
        } else {
            const float step = kCardW + 8;
            const float width = step * static_cast<float>(seats - 1) - 8;
            z.x = 620 - width / 2 + step * static_cast<float>(rel - 1);
            z.y = 225;
        }
        SceneCard c;
        c.card = p.second;
        c.glow = p.first == glowSeat;
        z.cards.push_back(c);
        sc.zones.push_back(z);
    }
}

std::string pairName(const Match& m, int a, int b) { return m.seatName(a) + " and " + m.seatName(b); }

} // namespace ct::tricks
