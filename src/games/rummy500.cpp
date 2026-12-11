// Rummy 500 (docs/rules/rummy500.md): 2-6 players meld sets and runs for
// points, taking cards from anywhere in the spread-out discard pile as long
// as the deepest one is melded at once. Jokers are wild. First to 500.
#include <algorithm>
#include <cstdlib>
#include <optional>
#include <sstream>

#include "cards/table.hpp"
#include "families/rummy/rummy.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

enum Opt { kOptTarget, kOptAces, kOptDeep, kOptGoOut, kOptJokers, kOptValues };
enum ActType { kDraw = 0, kTake = 1, kMeld = 2, kLayoff = 3, kDiscard = 4, kView = 5 };
enum UseMode { kNoUse = 0, kUseMeld = 1, kUseLayoff = 2 };
enum Phase { kDrawPhase, kPlayPhase, kOver };
enum ButtonId { kBtnMeld = 1, kBtnDiscard = 2, kBtnView = 3 };
enum ZoneId { kZStock = 1, kZDiscard = 2, kZTable = 3, kZMeld = 10 };

constexpr int kViews = 2;
const char* const kViewNames[kViews] = {"suit", "rank"};

// A meld on the table. `as` is the rank each card stands for: for a run its
// place (ace 1 low or 14 high), for a set the set's rank (ace 14).
struct TMeld {
    bool run = false;
    std::vector<Card> cards;
    std::vector<int> as, owner;
};

struct Rules {
    bool aceHigh = true;    // Q-K-A allowed
    bool twoPacks = false;  // groups need different suits
    bool fives = false;     // 5/10/15 values
};

int natPos(Card c, bool high) { return rankOf(c) == kAce ? (high ? 14 : 1) : rankOf(c); }

// The points a card is worth (as melded with `as`, or in the hand with as = 0).
int cardValue(Card c, int as, const Rules& r) {
    if (isJoker(c)) return 15;
    const int rk = rankOf(c);
    if (rk == kAce) return as == 1 ? (r.fives ? 5 : 1) : 15;
    if (r.fives) return rk >= 10 ? 10 : 5;
    return rk >= 10 ? 10 : rk;
}

// Checks a whole meld (cards with stated ranks); fills `out` sorted.
bool validMeld(const std::vector<Card>& cards, const std::vector<int>& as, const Rules& r, TMeld* out = nullptr) {
    const size_t n = cards.size();
    if (n < 3 || as.size() != n) return false;
    int naturals = 0;
    for (Card c : cards) naturals += !isJoker(c);
    if (naturals == 0) return false;
    for (size_t i = 0; i < n; ++i)
        if (cards[i] < 0 || cards[i] > kJoker) return false;
    // A set: every card stands for the same rank.
    bool sameAs = true;
    for (size_t i = 1; i < n; ++i) sameAs = sameAs && as[i] == as[0];
    if (sameAs) {
        const int rk = as[0];
        if (rk < 2 || rk > 14 || n > 4) return false;
        int suits = 0;
        for (size_t i = 0; i < n; ++i) {
            if (isJoker(cards[i])) continue;
            if (rankOf(cards[i]) != rk) return false;
            const int bit = 1 << (suitOf(cards[i]) & 3);
            if (r.twoPacks && (suits & bit)) return false;
            suits |= bit;
        }
        if (out) {
            out->run = false;
            std::vector<size_t> idx(n);
            for (size_t i = 0; i < n; ++i) idx[i] = i;
            std::stable_sort(idx.begin(), idx.end(), [&](size_t a, size_t b) {
                return (isJoker(cards[a]) ? 9 : suitOf(cards[a])) < (isJoker(cards[b]) ? 9 : suitOf(cards[b]));
            });
            out->cards.clear();
            out->as.clear();
            for (size_t i : idx) out->cards.push_back(cards[i]), out->as.push_back(rk);
        }
        return true;
    }
    // A run: one suit, places all different and in sequence.
    int suit = -1;
    std::vector<int> pos;
    for (size_t i = 0; i < n; ++i) {
        const int p = as[i];
        if (p < 1 || p > 14 || (p == 14 && !r.aceHigh)) return false;
        if (!isJoker(cards[i])) {
            const Card c = cards[i];
            if (suit < 0) suit = suitOf(c);
            if (suitOf(c) != suit) return false;
            if (rankOf(c) == kAce ? (p != 1 && p != 14) : p != rankOf(c)) return false;
        }
        pos.push_back(p);
    }
    std::vector<int> sorted = pos;
    std::sort(sorted.begin(), sorted.end());
    for (size_t i = 1; i < n; ++i)
        if (sorted[i] != sorted[i - 1] + 1) return false;
    if (out) {
        out->run = true;
        std::vector<size_t> idx(n);
        for (size_t i = 0; i < n; ++i) idx[i] = i;
        std::sort(idx.begin(), idx.end(), [&](size_t a, size_t b) { return pos[a] < pos[b]; });
        out->cards.clear();
        out->as.clear();
        for (size_t i : idx) out->cards.push_back(cards[i]), out->as.push_back(pos[i]);
    }
    return true;
}

// Stated ranks for `add` so that `base` (fixed, with its ranks) plus `add` is
// a valid meld: jokers fill gaps in a run first, then extend it upwards,
// then downwards. preferSet: try a set first when both would do.
std::optional<std::vector<int>> chooseAs(const std::vector<Card>& baseCards, const std::vector<int>& baseAs,
                                         const std::vector<Card>& add, const Rules& r, bool preferSet = true) {
    std::vector<Card> all = baseCards;
    all.insert(all.end(), add.begin(), add.end());
    if (all.size() < 3) return std::nullopt;
    auto check = [&](const std::vector<int>& as) {
        std::vector<int> full = baseAs;
        full.insert(full.end(), as.begin(), as.end());
        return validMeld(all, full, r);
    };
    // As a set.
    auto asSet = [&]() -> std::optional<std::vector<int>> {
        int rk = 0;
        if (!baseAs.empty()) rk = baseAs[0];
        for (Card c : add)
            if (!isJoker(c) && !rk) rk = rankOf(c);
        if (!rk) return std::nullopt;
        std::vector<int> as(add.size(), rk);
        if (check(as)) return as;
        return std::nullopt;
    };
    // As a run.
    auto asRun = [&](bool high) -> std::optional<std::vector<int>> {
        std::vector<int> used = baseAs;
        std::vector<int> as(add.size(), 0);
        int jokers = 0;
        for (size_t i = 0; i < add.size(); ++i) {
            if (isJoker(add[i])) {
                ++jokers;
                continue;
            }
            as[i] = natPos(add[i], high);
            used.push_back(as[i]);
        }
        if (used.empty()) return std::nullopt;
        std::sort(used.begin(), used.end());
        const int lo = used.front(), hi = used.back();
        std::vector<int> fill;
        for (int p = lo; p <= hi; ++p)
            if (!std::binary_search(used.begin(), used.end(), p)) fill.push_back(p);
        const int top = r.aceHigh ? 14 : 13;
        for (int p = hi + 1; p <= top && static_cast<int>(fill.size()) < jokers; ++p) fill.push_back(p);
        for (int p = lo - 1; p >= 1 && static_cast<int>(fill.size()) < jokers; --p) fill.push_back(p);
        if (static_cast<int>(fill.size()) < jokers) return std::nullopt;
        size_t k = 0;
        for (size_t i = 0; i < add.size(); ++i)
            if (isJoker(add[i])) as[i] = fill[k++];
        if (k < fill.size()) return std::nullopt; // gaps left unfilled
        if (check(as)) return as;
        return std::nullopt;
    };
    const bool baseIsSet = baseAs.size() >= 2 && baseAs[0] == baseAs[1];
    const bool baseIsRun = baseAs.size() >= 2 && baseAs[0] != baseAs[1];
    if (!baseIsRun && preferSet)
        if (auto s = asSet()) return s;
    if (!baseIsSet) {
        if (auto s = asRun(false)) return s;
        if (r.aceHigh)
            if (auto s = asRun(true)) return s;
    }
    if (!baseIsRun && !preferSet)
        if (auto s = asSet()) return s;
    return std::nullopt;
}

int r500Value(Card c) { return cardValue(c, 0, Rules{}); }
int r500FiveValue(Card c) {
    Rules r;
    r.fives = true;
    return cardValue(c, 0, r);
}

class Rummy500 : public Match {
public:
    explicit Rummy500(const Setup& s, const rummy::TestDeal* test = nullptr) : Match(s) {
        const int n = seats();
        scores_.assign(static_cast<size_t>(n), 0);
        view_.assign(static_cast<size_t>(n), 0);
        rules_.aceHigh = setup_.opt(kOptAces) == 0;
        rules_.twoPacks = n >= 5;
        rules_.fives = setup_.opt(kOptValues) == 1;
        dealer_ = rng_.below(n);
        if (test) {
            if (static_cast<int>(test->scores.size()) == n) scores_ = test->scores;
            dealer_ = test->dealer % n;
        }
        startHand(test);
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Rummy500>(*this); }
    int score(int s) const { return scores_[static_cast<size_t>(s)]; }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        if (phase_ == kOver) return {};
        return {turn_};
    }

    bool isLegal(const Action& a) const override {
        if (phase_ == kOver || a.seat != turn_) return false;
        const auto& hand = hands_[static_cast<size_t>(a.seat)];
        switch (a.type) {
        case kView: return a.args.size() == 1 && a.args[0] >= 0 && a.args[0] < kViews;
        case kDraw: return phase_ == kDrawPhase && a.args.empty();
        case kTake: {
            if (phase_ != kDrawPhase || a.args.size() < 2) return false;
            const int k = a.args[0], mode = a.args[1];
            if (k < 1 || k > static_cast<int>(discard_.size())) return false;
            const Card deepest = discard_[discard_.size() - static_cast<size_t>(k)];
            std::vector<Card> after = hand;
            after.insert(after.end(), discard_.end() - k, discard_.end());
            if (mode == kNoUse) return a.args.size() == 2 && k == 1;
            if (mode == kUseLayoff && setup_.opt(kOptDeep) == 1 && k > 1) return false; // must be a new meld
            std::vector<int> rest(a.args.begin() + 2, a.args.end());
            std::vector<Card> used;
            if (!checkUse(mode, rest, after, &used)) return false;
            if (!hasCard(used, deepest)) return false;
            return leavesOk(after.size() - used.size());
        }
        case kMeld: {
            if (phase_ != kPlayPhase) return false;
            std::vector<Card> used;
            return checkUse(kUseMeld, a.args, hand, &used) && leavesOk(hand.size() - used.size());
        }
        case kLayoff: {
            if (phase_ != kPlayPhase) return false;
            std::vector<Card> used;
            return checkUse(kUseLayoff, a.args, hand, &used) && leavesOk(hand.size() - used.size());
        }
        case kDiscard: {
            if (phase_ != kPlayPhase || a.args.size() != 1 || !hasCard(hand, a.args[0])) return false;
            return a.args[0] != takenTop_ || hand.size() == 1;
        }
        }
        return false;
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (phase_ == kOver || seat != turn_) return v;
        const auto& hand = hands_[static_cast<size_t>(seat)];
        auto add = [&](const Action& a) {
            if (isLegal(a)) v.push_back(a);
        };
        if (phase_ == kDrawPhase) {
            add({kDraw, seat, {}});
            add({kTake, seat, {1, kNoUse}});
            for (int k = 1; k <= static_cast<int>(discard_.size()); ++k)
                if (auto a = takeWithUse(seat, k)) add(*a);
            return v;
        }
        for (const Action& a : meldActions(seat)) add(a);
        for (Card c : hand) add({kDiscard, seat, {c}});
        return v;
    }

    std::vector<int> standings() const override {
        std::vector<int> order(static_cast<size_t>(seats()));
        for (int s = 0; s < seats(); ++s) order[static_cast<size_t>(s)] = s;
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return score(a) > score(b); });
        return order;
    }

    std::string resultText() const override {
        const auto st = standings();
        return seatName(st[0]) + " wins with " + std::to_string(score(st[0])) + " points!";
    }
    std::string resultScore(int s) const override { return countOf(score(s), "point"); }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Rummy 500. You score points for the cards you lay on the table in sets (three or "
                     "four of a rank, like 9-9-9) and runs (three or more in a row in one suit, like 4-5-6 of "
                     "spades). Cards left in your hand when someone goes out count against you. First to " +
                         std::to_string(target()) + " wins.",
                     kPointNothing});
        t.push_back({"These are your cards. Only you can see them. The Sort button puts them by suit or by rank.",
                     kZoneHand});
        t.push_back({"The other players. Their cards are face down.", kZoneOpponent + (viewer + 1) % seats()});
        t.push_back({"The stock: draw the top card, unseen.", kZStock});
        t.push_back({"The discard pile is spread out so you can see every card. You may take the top card, or any "
                     "card further down - but then you take all the cards above it too, and you must lay the "
                     "deepest one you took on the table straight away.",
                     kZDiscard});
        t.push_back({"Sets and runs go on the table here, where everybody can add to them. A card you add to "
                     "anyone's meld scores for you.",
                     kZTable});
        t.push_back({"A turn: draw (stock or discard pile), lay down any sets and runs you like (select cards, press "
                     "Meld) or add cards to melds on the table (select, then click the meld), then discard one card "
                     "(select it, press Discard). Jokers are wild. When someone runs out of cards the hand ends.",
                     kPointButtons});
        t.push_back({"Card values: 2 to 10 their number, pictures 10, aces 15 (1 in A-2-3), jokers 15. The scores "
                     "are here.",
                     kPointSidebar});
        t.push_back({"Every move is written here, newest at the bottom.", kPointLog});
        t.push_back({"This line always says what to do now. Rules shows the full rules at any time.", kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        const auto plays = meldActions(seat);
        std::string melds;
        int meldCount = 0, layCount = 0;
        for (const Action& a : plays) {
            if (a.type == kMeld) {
                ++meldCount;
                if (meldCount <= 3) melds += (melds.empty() ? "" : "; ") + describe(a);
            } else {
                ++layCount;
            }
        }
        if (phase_ == kDrawPhase) {
            std::string t = "Your turn: first take a card. Click the stock for an unknown card, or a card in the "
                            "discard pile. ";
            if (!discard_.empty())
                t += "Taking the top card (" + cardName(discard_.back()) +
                     ") is always allowed. Taking a deeper card means you also take everything above it, and you must "
                     "use that deepest card at once: before clicking it, select the cards from your hand that make a "
                     "set or run with it (none needed if it fits a meld on the table). ";
            bool any = false;
            for (int k = 2; k <= static_cast<int>(discard_.size()) && !any; ++k) any = takeWithUse(seat, k).has_value();
            t += any ? "There is a card further down you could use now. "
                     : "No deeper card can be used right now. ";
            t += "Big pickups give you more to meld, but cards still in your hand when someone goes out count against you.";
            if (stock_.empty()) t += " The stock is empty: if you draw from it, the hand ends now.";
            return t;
        }
        std::string t;
        if (meldCount > 0) t = "You can lay down: " + melds + ". Select those cards and press Meld. ";
        else t = "You have no new set or run to lay down. ";
        if (layCount > 0) t += "You can also add cards to melds on the table: select them and click the meld. ";
        if (mustUse_ != kNoCard)
            t += "Remember: the " + cardName(mustUse_) + " is already on the table. ";
        t += "Melding scores the cards' points for you and gets them out of your hand. Then discard one card: select it "
             "and press Discard (or click the pile). Don't throw a card the next player can use on the table.";
        if (takenTop_ != kNoCard && hand.size() > 1)
            t += " You may not throw back the " + cardName(takenTop_) + " you just took.";
        if (setup_.opt(kOptGoOut) == 1) t += " To go out you must keep one card to discard last.";
        else t += " If you meld or lay off every card, you go out at once and the hand ends.";
        return t;
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        if (phase_ == kDrawPhase) return chooseDraw(seat, level);
        // Melds and lay-offs first, then the discard.
        if (level >= 2 || rng.below(4) != 0) {
            auto plays = meldActions(seat);
            if (!plays.empty()) {
                // The most points first.
                const Action* best = nullptr;
                int bestPts = -1;
                for (const Action& a : plays) {
                    const int p = actionPoints(a);
                    if (p > bestPts) bestPts = p, best = &a;
                }
                if (best && isLegal(*best)) return *best;
            }
        }
        return {kDiscard, seat, {chooseDiscard(seat, level, rng)}};
    }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc;
        const int n = seats();
        const bool seated = viewer >= 0 && viewer < n;
        std::vector<int> counts(static_cast<size_t>(n));
        std::vector<std::string> line2(static_cast<size_t>(n));
        for (int s = 0; s < n; ++s) {
            counts[static_cast<size_t>(s)] = static_cast<int>(hands_[static_cast<size_t>(s)].size());
            line2[static_cast<size_t>(s)] = "Score " + std::to_string(score(s)) + "  melded " + std::to_string(melded(s)) +
                                            (s == dealer_ ? "  (dealer)" : "");
        }
        addTable(sc, viewer, n, counts, line2, waitingOn());

        Zone st;
        st.id = kZStock;
        st.lay = Lay::Pile;
        st.x = 258;
        st.y = 172;
        st.scale = 0.8f;
        st.label = "Stock";
        st.showEmpty = true;
        st.target = true;
        if (!stock_.empty()) st.cards.push_back(SceneCard{kNoCard, false});
        st.count = static_cast<int>(stock_.size());
        sc.zones.push_back(st);

        Zone dz;
        dz.id = kZDiscard;
        dz.lay = Lay::Fan;
        dz.x = 345;
        dz.y = 172;
        dz.w = 1030 - 345;
        dz.scale = 0.8f;
        dz.label = "Discards";
        dz.showEmpty = true;
        for (size_t i = 0; i < discard_.size(); ++i) {
            SceneCard c{discard_[i], true};
            c.glow = i + 1 == discard_.size();
            dz.cards.push_back(c);
        }
        sc.zones.push_back(dz);

        // Melds on the table.
        if (table_.empty()) {
            Zone tz;
            tz.id = kZTable;
            tz.lay = Lay::Row;
            tz.x = 600;
            tz.y = 330;
            tz.label = "Melds go here";
            sc.zones.push_back(tz);
        } else {
            // Centred under where "Melds go here" was, spread so each card
            // shows, each labelled with who laid its cards (they score for
            // them) and what a joker in a run stands for.
            std::vector<int> cnt;
            for (const TMeld& m : table_) cnt.push_back(static_cast<int>(m.cards.size()));
            std::vector<rummy::Placed> at;
            rummy::PackStyle style;
            style.step = rummy::kWideStep;
            style.centre = true;
            const float scale = rummy::packMelds(cnt, {}, 264, 296, 1035 - 264, 500 - 296, at, 0.6f, 0.3f, 20, style);
            for (size_t i = 0; i < table_.size(); ++i) {
                const TMeld& m = table_[i];
                Zone z = rummy::meldZone(kZMeld + static_cast<int>(i), m.cards, at[i], scale);
                z.target = true;
                for (size_t j = 0; j < z.cards.size(); ++j) z.cards[j].glow = m.owner[j] == viewer && seated;
                std::string who;
                for (int s = 0; s < n; ++s)
                    if (std::find(m.owner.begin(), m.owner.end(), s) != m.owner.end())
                        who += (who.empty() ? "" : " + ") + seatName(s);
                std::string jokers;
                for (size_t j = 0; j < m.cards.size(); ++j)
                    if (m.run && isJoker(m.cards[j])) jokers += (jokers.empty() ? "" : ", ") + rummy::placeName(m.as[j]);
                z.label = who + (jokers.empty() ? "" : ", joker as " + jokers);
                sc.zones.push_back(z);
            }
        }

        if (seated) {
            const auto shown = shownHand(viewer);
            // (The card just taken may be melded but not thrown back: it stays clickable.)
            sc.zones.push_back(handZone(shown, nullptr, sel));
        }

        const bool myTurn = seated && viewer == turn_ && phase_ != kOver;
        const auto chosen = seated ? selectedCards(sel, kZoneHand, shownHand(viewer)) : std::vector<Card>{};
        if (phase_ == kOver) {
            sc.prompt = resultText();
        } else if (!myTurn) {
            sc.prompt = "Waiting for " + seatName(turn_) + (phase_ == kDrawPhase ? " to draw." : " to play.");
        } else if (phase_ == kDrawPhase) {
            sc.prompt = stock_.empty() ? "The stock is empty: take from the pile, or click the stock to end the hand."
                                       : "Draw: click the stock or the top discard. For a lower discard, first select "
                                         "the hand cards to meld it with.";
        } else {
            sc.prompt = "Meld (select, press Meld), lay off (select, click a meld), then discard (or click the pile).";
            const bool meldOk = !chosen.empty() && meldFromSelection(viewer, chosen).has_value();
            sc.buttons.push_back({kBtnMeld, "Meld", meldOk});
            sc.buttons.push_back({kBtnDiscard, "Discard", chosen.size() == 1 && isLegal({kDiscard, viewer, {chosen[0]}})});
        }
        if (myTurn) sc.buttons.push_back({kBtnView, std::string("Sort: ") + kViewNames[view_[static_cast<size_t>(viewer)]]});

        sc.sidebar.push_back("Hand " + std::to_string(handNo_) + "   (game to " + std::to_string(target()) + ")");
        sc.sidebar.push_back(rules_.aceHigh ? "Aces high or low in runs" : "Aces low in runs");
        sc.sidebar.push_back("(+n): points on the table");
        sc.sidebar.push_back("");
        for (int s : standings())
            sc.sidebar.push_back(seatName(s) + ": " + std::to_string(score(s)) + "  (+" + std::to_string(melded(s)) + ")");
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer != turn_ || phase_ == kOver) return r;
        auto act = [&](const Action& a) {
            if (isLegal(a)) {
                r.act = true;
                r.action = a;
                sel.clear();
                return true;
            }
            return false;
        };
        const auto shown = shownHand(viewer);
        const auto chosen = selectedCards(sel, kZoneHand, shown);
        if (p.kind == Pick::ButtonPick) {
            if (p.button == kBtnView) {
                act({kView, viewer, {(view_[static_cast<size_t>(viewer)] + 1) % kViews}});
                sel.clear();
            } else if (p.button == kBtnMeld) {
                if (auto a = meldFromSelection(viewer, chosen)) act(*a);
            } else if (p.button == kBtnDiscard && chosen.size() == 1) {
                act({kDiscard, viewer, {chosen[0]}});
            }
            return r;
        }
        if (p.zone == kZoneHand && p.kind == Pick::CardPick && p.index >= 0 && p.index < static_cast<int>(shown.size())) {
            toggle(sel, p, shown.size());
            return r;
        }
        if (p.zone == kZStock) {
            act({kDraw, viewer, {}});
            return r;
        }
        if (p.zone == kZDiscard && phase_ == kPlayPhase && chosen.size() == 1) {
            act({kDiscard, viewer, {chosen[0]}});
            return r;
        }
        if (p.zone == kZDiscard && p.kind == Pick::CardPick && phase_ == kDrawPhase && p.index >= 0 &&
            p.index < static_cast<int>(discard_.size())) {
            const int k = static_cast<int>(discard_.size()) - p.index;
            if (k == 1 && chosen.empty()) {
                act({kTake, viewer, {1, kNoUse}});
                return r;
            }
            if (auto a = takeFromSelection(viewer, k, chosen)) act(*a);
            return r;
        }
        if (p.zone >= kZMeld && p.zone < kZMeld + static_cast<int>(table_.size()) && phase_ == kPlayPhase &&
            !chosen.empty()) {
            const int m = p.zone - kZMeld;
            const TMeld& tm = table_[static_cast<size_t>(m)];
            if (auto as = chooseAs(tm.cards, tm.as, chosen, rules_)) act(layoffAction(viewer, m, chosen, *as));
        }
        return r;
    }

protected:
    void doApply(const Action& a) override {
        auto& hand = hands_[static_cast<size_t>(a.seat)];
        auto& known = known_[static_cast<size_t>(a.seat)];
        switch (a.type) {
        case kView: view_[static_cast<size_t>(a.seat)] = a.args[0]; return;
        case kDraw:
            if (stock_.empty()) {
                say(seatName(a.seat) + " ends the hand: the stock is empty.");
                endHand(-1);
                return;
            }
            hand.push_back(stock_.back());
            say(seatName(a.seat) + " draws from the stock.");
            say("Drawn: the " + cardName(stock_.back()) + ".", a.seat); // only the player sees which card
            stock_.pop_back();
            takenTop_ = kNoCard;
            mustUse_ = kNoCard;
            phase_ = kPlayPhase;
            return;
        case kTake: {
            const int k = a.args[0], mode = a.args[1];
            std::vector<Card> taken(discard_.end() - k, discard_.end());
            discard_.resize(discard_.size() - static_cast<size_t>(k));
            hand.insert(hand.end(), taken.begin(), taken.end());
            known.insert(known.end(), taken.begin(), taken.end());
            takenTop_ = k == 1 ? taken[0] : kNoCard;
            mustUse_ = kNoCard;
            phase_ = kPlayPhase;
            if (k == 1) say(seatName(a.seat) + " takes the " + cardName(taken[0]) + ".");
            else say(seatName(a.seat) + " takes " + std::to_string(k) + " cards from the " + cardName(taken[0]) + " up.");
            if (mode != kNoUse) {
                mustUse_ = taken[0];
                std::vector<int> rest(a.args.begin() + 2, a.args.end());
                playUse(a.seat, mode, rest);
            }
            return;
        }
        case kMeld:
        case kLayoff: playUse(a.seat, a.type == kMeld ? kUseMeld : kUseLayoff, a.args); return;
        case kDiscard: {
            const Card c = a.args[0];
            removeCards(hand, {c});
            removeCards(known, {c});
            discard_.push_back(c);
            say(seatName(a.seat) + " discards the " + cardName(c) + ".");
            if (hand.empty()) {
                say(seatName(a.seat) + " goes out!");
                endHand(a.seat);
                return;
            }
            turn_ = (turn_ + 1) % seats();
            phase_ = kDrawPhase;
            takenTop_ = mustUse_ = kNoCard;
            return;
        }
        }
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        std::vector<Card*> slots;
        for (int s = 0; s < seats(); ++s) {
            if (s == seat) continue;
            std::vector<Card> known = known_[static_cast<size_t>(s)];
            for (Card& c : hands_[static_cast<size_t>(s)]) {
                auto it = std::find(known.begin(), known.end(), c);
                if (it != known.end()) known.erase(it);
                else slots.push_back(&c);
            }
        }
        for (Card& c : stock_) slots.push_back(&c);
        shuffleSlots(slots, rng);
    }

private:
    // ---- State --------------------------------------------------------------
    std::vector<std::vector<Card>> hands_, known_;
    std::vector<Card> stock_, discard_;
    std::vector<TMeld> table_;
    std::vector<int> scores_, view_;
    Rules rules_;
    Phase phase_ = kDrawPhase;
    int handNo_ = 0, dealer_ = 0, turn_ = 0;
    Card takenTop_ = kNoCard, mustUse_ = kNoCard;

    int target() const {
        static const int v[] = {500, 250, 1000};
        return v[std::clamp(setup_.opt(kOptTarget), 0, 2)];
    }
    int value(Card c, int as = 0) const { return cardValue(c, as, rules_); }
    rummy::ValueFn handValueFn() const { return rules_.fives ? &r500FiveValue : &r500Value; }

    int melded(int s) const {
        int p = 0;
        for (const TMeld& m : table_)
            for (size_t i = 0; i < m.cards.size(); ++i)
                if (m.owner[i] == s) p += value(m.cards[i], m.as[i]);
        return p;
    }

    bool leavesOk(size_t left) const { return left > 0 || setup_.opt(kOptGoOut) == 0; }

    // Meld: [n, cards.., as..]. Layoff: [meld, n, cards.., as..]. Checks the
    // cards are in `hand` and the result is a valid meld.
    bool checkUse(int mode, const std::vector<int>& args, const std::vector<Card>& hand, std::vector<Card>* used) const {
        size_t at = 0;
        int m = -1;
        if (mode == kUseLayoff) {
            if (args.empty()) return false;
            m = args[at++];
            if (m < 0 || m >= static_cast<int>(table_.size())) return false;
        } else if (mode != kUseMeld) {
            return false;
        }
        if (at >= args.size()) return false;
        const int n = args[at++];
        if (n < 1 || args.size() != at + 2 * static_cast<size_t>(n)) return false;
        std::vector<Card> cs(args.begin() + static_cast<long>(at), args.begin() + static_cast<long>(at) + n);
        std::vector<int> as(args.begin() + static_cast<long>(at) + n, args.end());
        if (!hasAll(hand, cs)) return false;
        if (used) *used = cs;
        if (mode == kUseMeld) return validMeld(cs, as, rules_);
        const TMeld& tm = table_[static_cast<size_t>(m)];
        std::vector<Card> all = tm.cards;
        std::vector<int> allAs = tm.as;
        all.insert(all.end(), cs.begin(), cs.end());
        allAs.insert(allAs.end(), as.begin(), as.end());
        if (tm.run) {
            // A run stays a run (and a set a set): the stated ranks decide.
            bool sameAs = true;
            for (size_t i = 1; i < allAs.size(); ++i) sameAs = sameAs && allAs[i] == allAs[0];
            if (sameAs) return false;
        }
        return validMeld(all, allAs, rules_);
    }

    void playUse(int seat, int mode, const std::vector<int>& args) {
        auto& hand = hands_[static_cast<size_t>(seat)];
        auto& known = known_[static_cast<size_t>(seat)];
        size_t at = 0;
        int m = -1;
        if (mode == kUseLayoff) m = args[at++];
        const int n = args[at++];
        std::vector<Card> cs(args.begin() + static_cast<long>(at), args.begin() + static_cast<long>(at) + n);
        std::vector<int> as(args.begin() + static_cast<long>(at) + n, args.end());
        removeCards(hand, cs);
        for (Card c : cs) removeCards(known, {c});
        std::vector<Card> all;
        std::vector<int> allAs, owners;
        if (m >= 0) {
            const TMeld& tm = table_[static_cast<size_t>(m)];
            all = tm.cards;
            allAs = tm.as;
            owners = tm.owner;
        }
        all.insert(all.end(), cs.begin(), cs.end());
        allAs.insert(allAs.end(), as.begin(), as.end());
        owners.insert(owners.end(), cs.size(), seat);
        // Sort the meld, keeping each card's owner with it.
        TMeld sorted;
        validMeld(all, allAs, rules_, &sorted);
        // Owners follow the cards: match card + as pairs.
        std::vector<bool> usedIdx(all.size(), false);
        for (size_t j = 0; j < sorted.cards.size(); ++j)
            for (size_t i = 0; i < all.size(); ++i)
                if (!usedIdx[i] && all[i] == sorted.cards[j] && allAs[i] == sorted.as[j]) {
                    usedIdx[i] = true;
                    sorted.owner.push_back(owners[i]);
                    break;
                }
        if (m >= 0) {
            // "Dev lays off the 7 of Clubs and a joker (as the 8) on the 4 to 6 of Clubs."
            const TMeld& old = table_[static_cast<size_t>(m)];
            std::string what;
            for (size_t i = 0; i < cs.size(); ++i) {
                what += i ? (i + 1 == cs.size() ? " and " : ", ") : "";
                if (!isJoker(cs[i])) what += "the " + cardName(cs[i]);
                else what += sorted.run ? "a joker (as the " + rummy::placeName(as[i]) + ")" : "a joker";
            }
            say(seatName(seat) + " lays off " + what + " on " + rummy::meldWords(old.cards, old.run, old.as) + ".");
            table_[static_cast<size_t>(m)] = sorted;
        } else {
            table_.push_back(sorted);
            say(seatName(seat) + " melds " + rummy::meldWords(sorted.cards, sorted.run, sorted.as) + ".");
        }
        if (hand.empty()) {
            say(seatName(seat) + " goes out!");
            endHand(seat);
        }
    }

    std::vector<Card> shownHand(int s) const {
        const auto& h = hands_[static_cast<size_t>(s)];
        if (view_[static_cast<size_t>(s)] == 1) return rummy::sortedByRank(h, true);
        return sortedHand(h, kAce);
    }

    void startHand(const rummy::TestDeal* test) {
        const int n = seats();
        ++handNo_;
        if (!test && handNo_ > 1) dealer_ = (dealer_ + 1) % n;
        hands_.assign(static_cast<size_t>(n), {});
        known_.assign(static_cast<size_t>(n), {});
        table_.clear();
        takenTop_ = mustUse_ = kNoCard;
        if (test) {
            for (size_t s = 0; s < test->hands.size() && s < hands_.size(); ++s) hands_[s] = test->hands[s];
            discard_ = test->discard;
            stock_ = test->stock;
        } else {
            const int jokers = setup_.opt(kOptJokers) == 1 ? 0 : (rules_.twoPacks ? 4 : 2);
            std::vector<Card> deck = makeDeck(rules_.twoPacks ? 2 : 1, jokers);
            rng_.shuffle(deck);
            const int each = n == 2 ? 13 : 7;
            size_t k = 0;
            for (int i = 0; i < each; ++i)
                for (int j = 1; j <= n; ++j) hands_[static_cast<size_t>((dealer_ + j) % n)].push_back(deck[k++]);
            discard_ = {deck[k++]};
            stock_.assign(deck.begin() + static_cast<long>(k), deck.end());
        }
        phase_ = kDrawPhase;
        turn_ = (dealer_ + 1) % n;
        say("Hand " + std::to_string(handNo_) + ": " + seatName(dealer_) + " deals.");
    }

    void endHand(int out) {
        const int n = seats();
        std::ostringstream sum;
        sum << "End of hand " << handNo_ << ": "
            << (out >= 0 ? seatName(out) + " went out." : std::string("the stock ran out.")) << "\n\n";
        for (int s = 0; s < n; ++s) {
            const int plus = melded(s);
            int minus = 0;
            for (Card c : hands_[static_cast<size_t>(s)]) minus += value(c);
            scores_[static_cast<size_t>(s)] += plus - minus;
            sum << seatName(s) << ": melded " << plus << ", in hand " << (minus ? "-" : "") << minus << ": "
                << (plus - minus >= 0 ? "+" : "") << plus - minus << "  (total " << score(s) << ")\n";
        }
        say("Hand " + std::to_string(handNo_) + " is over.");
        int top = -1 << 30, tops = 0;
        for (int s = 0; s < n; ++s) top = std::max(top, score(s));
        for (int s = 0; s < n; ++s) tops += score(s) == top;
        if (top >= target() && tops == 1) {
            phase_ = kOver;
            sum << "\n" << resultText();
            say(resultText());
            pause(sum.str());
            return;
        }
        if (top >= target()) sum << "\nThe highest score is tied: one more hand.";
        pause(sum.str());
        startHand(nullptr);
    }

    // ---- Building actions ---------------------------------------------------

    static Action meldAction(int seat, const std::vector<Card>& cs, const std::vector<int>& as) {
        Action a{kMeld, seat, {static_cast<int>(cs.size())}};
        a.args.insert(a.args.end(), cs.begin(), cs.end());
        a.args.insert(a.args.end(), as.begin(), as.end());
        return a;
    }
    static Action layoffAction(int seat, int m, const std::vector<Card>& cs, const std::vector<int>& as) {
        Action a{kLayoff, seat, {m, static_cast<int>(cs.size())}};
        a.args.insert(a.args.end(), cs.begin(), cs.end());
        a.args.insert(a.args.end(), as.begin(), as.end());
        return a;
    }

    std::optional<Action> meldFromSelection(int seat, const std::vector<Card>& cs) const {
        if (cs.size() < 3) return std::nullopt;
        if (auto as = chooseAs({}, {}, cs, rules_)) {
            Action a = meldAction(seat, cs, *as);
            if (isLegal(a)) return a;
        }
        return std::nullopt;
    }

    // Taking k cards, using the deepest with the selected hand cards (and,
    // if needed, some of the other cards taken).
    std::optional<Action> takeFromSelection(int seat, int k, const std::vector<Card>& chosen) const {
        if (k < 1 || k > static_cast<int>(discard_.size())) return std::nullopt;
        const Card deepest = discard_[discard_.size() - static_cast<size_t>(k)];
        std::vector<Card> above(discard_.end() - k + 1, discard_.end());
        const int extra = std::min(static_cast<int>(above.size()), 8);
        // Fewest extra cards first.
        std::vector<int> masks;
        for (int mask = 0; mask < (1 << extra); ++mask) masks.push_back(mask);
        std::stable_sort(masks.begin(), masks.end(), [](int x, int y) {
            return __builtin_popcount(static_cast<unsigned>(x)) < __builtin_popcount(static_cast<unsigned>(y));
        });
        for (int mask : masks) {
            std::vector<Card> cs = chosen;
            cs.push_back(deepest);
            for (int b = 0; b < extra; ++b)
                if (mask & (1 << b)) cs.push_back(above[static_cast<size_t>(b)]);
            if (cs.size() >= 3)
                if (auto as = chooseAs({}, {}, cs, rules_)) {
                    Action a = meldAction(seat, cs, *as);
                    a.type = kTake;
                    a.args.insert(a.args.begin(), {k, kUseMeld});
                    if (isLegal(a)) return a;
                }
            for (size_t m = 0; m < table_.size(); ++m)
                if (auto as = chooseAs(table_[m].cards, table_[m].as, cs, rules_)) {
                    Action a = layoffAction(seat, static_cast<int>(m), cs, *as);
                    a.type = kTake;
                    a.args.insert(a.args.begin(), {k, kUseLayoff});
                    if (isLegal(a)) return a;
                }
        }
        return std::nullopt;
    }

    // The melds and lay-offs a seat could make now (natural sets and runs
    // from its best arrangement, jokers with a pair, single-card lay-offs).
    std::vector<Action> meldActions(int seat) const {
        std::vector<Action> v;
        if (phase_ != kPlayPhase || seat != turn_) return v;
        const auto& hand = hands_[static_cast<size_t>(seat)];
        std::vector<Card> naturals;
        int jokers = 0;
        for (Card c : hand) {
            if (isJoker(c)) ++jokers;
            else naturals.push_back(c);
        }
        const auto arr = rummy::bestArrangement(naturals, handValueFn(), rules_.aceHigh, rules_.twoPacks, 20000);
        for (const auto& m : arr.melds)
            if (auto as = chooseAs({}, {}, m, rules_)) v.push_back(meldAction(seat, m, *as));
        if (jokers > 0) {
            // A joker with two deadwood cards that nearly make a meld.
            const auto& dw = arr.deadwood;
            for (size_t i = 0; i < dw.size(); ++i)
                for (size_t j = i + 1; j < dw.size(); ++j) {
                    const std::vector<Card> cs = {dw[i], dw[j], kJoker};
                    if (auto as = chooseAs({}, {}, cs, rules_)) v.push_back(meldAction(seat, cs, *as));
                }
        }
        for (size_t m = 0; m < table_.size(); ++m) {
            std::vector<Card> tried;
            for (Card c : hand) {
                if (hasCard(tried, c)) continue;
                tried.push_back(c);
                if (auto as = chooseAs(table_[m].cards, table_[m].as, {c}, rules_))
                    v.push_back(layoffAction(seat, static_cast<int>(m), {c}, *as));
            }
        }
        std::vector<Action> legal;
        for (const Action& a : v)
            if (isLegal(a)) legal.push_back(a);
        return legal;
    }

    int actionPoints(const Action& a) const {
        int pts = 0;
        const size_t at = a.type == kLayoff ? 1 : 0;
        const int n = a.args[at];
        for (int i = 0; i < n; ++i)
            pts += value(a.args[at + 1 + static_cast<size_t>(i)], a.args[at + 1 + static_cast<size_t>(n + i)]);
        // Jokers are best kept for a while by nobody: meld them too.
        return pts;
    }

    std::string describe(const Action& a) const {
        const size_t at = a.type == kLayoff ? 1 : 0;
        const size_t n = static_cast<size_t>(a.args[at]);
        const std::vector<Card> cs(a.args.begin() + static_cast<long>(at + 1), a.args.begin() + static_cast<long>(at + 1 + n));
        const std::vector<int> as(a.args.begin() + static_cast<long>(at + 1 + n), a.args.end());
        bool run = false;
        for (size_t i = 1; i < as.size(); ++i) run = run || as[i] != as[0];
        return rummy::meldWords(cs, run, as);
    }

    // ---- Computer players ---------------------------------------------------

    // A use of the deepest of k taken cards, if there is one.
    std::optional<Action> takeWithUse(int seat, int k) const {
        if (k < 1 || k > static_cast<int>(discard_.size())) return std::nullopt;
        const Card deepest = discard_[discard_.size() - static_cast<size_t>(k)];
        std::vector<Card> after = hands_[static_cast<size_t>(seat)];
        after.insert(after.end(), discard_.end() - k, discard_.end());
        std::vector<Card> naturals;
        int jokers = 0;
        for (Card c : after) {
            if (isJoker(c)) ++jokers;
            else naturals.push_back(c);
        }
        if (!isJoker(deepest)) {
            const auto arr = rummy::bestArrangement(naturals, handValueFn(), rules_.aceHigh, rules_.twoPacks, 4000);
            for (const auto& m : arr.melds)
                if (hasCard(m, deepest))
                    if (auto as = chooseAs({}, {}, m, rules_)) {
                        Action a = meldAction(seat, m, *as);
                        a.type = kTake;
                        a.args.insert(a.args.begin(), {k, kUseMeld});
                        if (isLegal(a)) return a;
                    }
        }
        for (size_t m = 0; m < table_.size(); ++m)
            if (auto as = chooseAs(table_[m].cards, table_[m].as, {deepest}, rules_)) {
                Action a = layoffAction(seat, static_cast<int>(m), {deepest}, *as);
                a.type = kTake;
                a.args.insert(a.args.begin(), {k, kUseLayoff});
                if (isLegal(a)) return a;
            }
        return std::nullopt;
    }

    // How good a hand is: points it could meld minus what it would cost.
    int handWorth(const std::vector<Card>& hand, int level = 2) const {
        std::vector<Card> naturals;
        int jokers = 0;
        for (Card c : hand) {
            if (isJoker(c)) ++jokers;
            else naturals.push_back(c);
        }
        const auto arr = rummy::bestArrangement(naturals, handValueFn(), rules_.aceHigh, rules_.twoPacks, 4000);
        int meldPts = 0;
        for (const auto& m : arr.melds)
            for (Card c : m) meldPts += value(c, rankOf(c) == kAce && hasCard(m, makeCard(suitOf(c), 2)) ? 1 : 0);
        int dw = arr.value;
        // Deadwood that fits the table melds counts as melded.
        for (Card c : arr.deadwood)
            for (const TMeld& m : table_)
                if (chooseAs(m.cards, m.as, {c}, rules_)) {
                    dw -= value(c);
                    meldPts += value(c);
                    break;
                }
        int near = 0;
        if (level >= 3) {
            // Pairs and near-runs among the deadwood: one more card makes a meld.
            const auto& d = arr.deadwood;
            for (size_t i = 0; i < d.size(); ++i)
                for (size_t j = i + 1; j < d.size(); ++j)
                    if (rankOf(d[i]) == rankOf(d[j]) ||
                        (suitOf(d[i]) == suitOf(d[j]) && std::abs(rankOf(d[i]) - rankOf(d[j])) <= 2))
                        near += 3;
        }
        return meldPts - dw + jokers * 25 + std::min(near, 15);
    }

    bool dangerNear() const {
        for (int s = 0; s < seats(); ++s)
            if (s != turn_ && hands_[static_cast<size_t>(s)].size() <= 1) return true;
        return false;
    }

    Action chooseDraw(int seat, int level) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        const int now = handWorth(hand, level);
        Action best{kDraw, seat, {}};
        // The stock: worth about the hand plus an average card.
        int bestGain = stock_.empty() ? 0 : 2;
        const int maxK = level <= 1 ? 1 : static_cast<int>(discard_.size());
        for (int k = 1; k <= maxK; ++k) {
            std::optional<Action> a = takeWithUse(seat, k);
            if (!a && k == 1 && !stock_.empty()) a = Action{kTake, seat, {1, kNoUse}};
            if (!a) continue;
            std::vector<Card> after = hand;
            after.insert(after.end(), discard_.end() - k, discard_.end());
            int gain = handWorth(after, level) - now;
            if (k == 1 && a->args[1] == kNoUse) gain -= 6; // shows the others what we collect
            if (level >= 3 && dangerNear()) gain -= 2 * (k - 1); // someone may go out: big pickups cost
            if (gain > bestGain) bestGain = gain, best = *a;
        }
        if (stock_.empty() && best.type == kDraw && level >= 1) return best; // ends the hand
        return best;
    }

    Card chooseDiscard(int seat, int level, tabletop::Rng& rng) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        std::vector<Card> cands;
        for (Card c : hand)
            if (c != takenTop_ || hand.size() == 1) cands.push_back(c);
        if (cands.empty()) cands = hand;
        if (level <= 1 && rng.below(2) == 0) return cands[static_cast<size_t>(rng.below(static_cast<int>(cands.size())))];
        const int next = (seat + 1) % seats();
        Card best = cands[0];
        int bestScore = 1 << 30;
        for (Card c : cands) {
            std::vector<Card> r = hand;
            removeCards(r, {c});
            int sc = -handWorth(r, level) * 4;
            if (isJoker(c)) sc += 200;
            // A card that goes on a table meld helps the next player.
            for (const TMeld& m : table_)
                if (chooseAs(m.cards, m.as, {c}, rules_)) {
                    sc += 30;
                    break;
                }
            if (level >= 3)
                for (Card k : known_[static_cast<size_t>(next)])
                    if (!isJoker(k) && !isJoker(c) &&
                        (rankOf(k) == rankOf(c) || (suitOf(k) == suitOf(c) && std::abs(rankOf(k) - rankOf(c)) <= 2)))
                        sc += 6;
            if (sc < bestScore) bestScore = sc, best = c;
        }
        return best;
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Rummy500>(s); }

} // namespace

namespace rummy {
std::unique_ptr<Match> makeRummy500Test(const Setup& s, const TestDeal& d) { return std::make_unique<Rummy500>(s, &d); }
int rummy500TestScore(const Match& m, int seat) {
    const auto* g = dynamic_cast<const Rummy500*>(&m);
    return g ? g->score(seat) : 0;
}
} // namespace rummy

const GameInfo& rummy500Info() {
    static const GameInfo info{
        "rummy500",
        "Rummy 500",
        "Rummy",
        "Meld from the discard pile; first to 500.",
        2,
        6,
        3,
        false,
        {
            {"target", "Game length", "The score that wins the game.", {"500", "250", "1000"}, 0},
            {"aces", "Aces in runs", "Whether Q-K-A is a run as well as A-2-3 (never K-A-2).",
             {"High or low", "Low only"}, 0},
            {"deep", "Taking a buried card", "What you must do with the deepest card you take from the pile.",
             {"Meld it or lay it off", "Start a new meld with it"}, 0},
            {"goout", "Going out", "Whether your last card must be a discard.", {"Any way", "Must discard last"}, 0},
            {"jokers", "Jokers", "Jokers are wild (two, or four with two packs).", {"On", "Off"}, 0},
            {"values", "Card values", "What the cards are worth.",
             {"Face value, aces 15", "5 / 10 / 15"}, 0},
        },
        &create,
        3, // you play first and hold a meld
    };
    return info;
}

} // namespace ct
