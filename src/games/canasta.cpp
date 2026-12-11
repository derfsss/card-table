// Canasta (docs/rules/canasta.md): classic partnership Canasta for four
// (two against two), with the two-player game and a three-player game, each
// for themselves. Two packs and four jokers; twos and jokers are wild; melds
// are of one rank; seven cards make a canasta.
#include <algorithm>
#include <array>
#include <optional>
#include <sstream>

#include "cards/table.hpp"
#include "families/rummy/rummy.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

enum Opt { kOptTarget, kOptPile, kOptMinMeld, kOptGoOut };
enum ActType { kDraw = 0, kTakePile = 1, kMeld = 2, kDiscard = 3, kView = 4 };
enum Phase { kDrawPhase, kPlayPhase, kOver };
enum ButtonId { kBtnMeld = 1, kBtnDiscard = 2, kBtnView = 3 };
enum ZoneId { kZStock = 1, kZPile = 2, kZMine = 3, kZTheirs = 4, kZMeld = 100 };
// Meld zone ids: kZMeld + side * 20 + rank (3..14); red threes: + 1.

constexpr int kViews = 2;
const char* const kViewNames[kViews] = {"rank", "suit"};

bool isWild(Card c) { return isJoker(c) || rankOf(c) == 2; }
bool isRedThree(Card c) { return !isJoker(c) && rankOf(c) == 3 && isRed(c); }
bool isBlackThree(Card c) { return !isJoker(c) && rankOf(c) == 3 && !isRed(c); }
bool isNatural(Card c) { return !isJoker(c) && rankOf(c) >= 4; }

int cardValue(Card c) {
    if (isJoker(c)) return 50;
    const int r = rankOf(c);
    if (r == 2 || r == kAce) return 20;
    if (r >= 8) return 10;
    return 5; // 3 (black), 4-7
}

struct CMeld {
    std::vector<Card> nat, wild;
    int size() const { return static_cast<int>(nat.size() + wild.size()); }
    bool canasta() const { return size() >= 7; }
    bool natural() const { return wild.empty(); }
};

struct Group {
    int rank = 0;
    std::vector<Card> cards;
};

// [g, rank, k, cards.., rank, k, cards..]
bool parseGroups(const std::vector<int>& args, std::vector<Group>& out) {
    out.clear();
    if (args.empty()) return false;
    const int g = args[0];
    if (g < 1 || g > 12) return false;
    size_t at = 1;
    for (int i = 0; i < g; ++i) {
        if (at + 2 > args.size()) return false;
        Group gr;
        gr.rank = args[at++];
        const int k = args[at++];
        if (k < 0 || at + static_cast<size_t>(k) > args.size()) return false;
        gr.cards.assign(args.begin() + static_cast<long>(at), args.begin() + static_cast<long>(at) + k);
        at += static_cast<size_t>(k);
        out.push_back(gr);
    }
    return at == args.size();
}

std::vector<int> encodeGroups(const std::vector<Group>& gs) {
    std::vector<int> a{static_cast<int>(gs.size())};
    for (const Group& g : gs) {
        a.push_back(g.rank);
        a.push_back(static_cast<int>(g.cards.size()));
        a.insert(a.end(), g.cards.begin(), g.cards.end());
    }
    return a;
}

class Canasta : public Match {
public:
    explicit Canasta(const Setup& s, const rummy::TestDeal* test = nullptr) : Match(s) {
        const int n = seats();
        sides_ = n == 4 ? 2 : n;
        scores_.assign(static_cast<size_t>(sides_), 0);
        view_.assign(static_cast<size_t>(n), 0);
        dealer_ = rng_.below(n);
        if (test) {
            if (static_cast<int>(test->scores.size()) == sides_) scores_ = test->scores;
            dealer_ = test->dealer % n;
        }
        startHand(test);
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Canasta>(*this); }
    int sideScore(int seat) const { return scores_[static_cast<size_t>(sideOf(seat))]; }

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
        case kDraw: return phase_ == kDrawPhase && a.args.empty() && !(stock_.empty() && mustTake(a.seat));
        case kTakePile: {
            if (phase_ != kDrawPhase || !canTakeTop()) return false;
            std::vector<Group> gs;
            if (!parseGroups(a.args, gs)) return false;
            return checkPlay(a.seat, gs, true, nullptr);
        }
        case kMeld: {
            if (phase_ != kPlayPhase) return false;
            std::vector<Group> gs;
            if (!parseGroups(a.args, gs)) return false;
            return checkPlay(a.seat, gs, false, nullptr);
        }
        case kDiscard:
            if (phase_ != kPlayPhase || a.args.size() != 1 || !hasCard(hand, a.args[0])) return false;
            return hand.size() >= 2 || canGoOut(sideOf(a.seat), canastas(sideOf(a.seat))) || !anyMeldLeft(a.seat);
        }
        return false;
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (phase_ == kOver || seat != turn_) return v;
        auto add = [&](const Action& a) {
            if (isLegal(a)) v.push_back(a);
        };
        if (phase_ == kDrawPhase) {
            add({kDraw, seat, {}});
            for (const auto& gs : takeOptions(seat)) add({kTakePile, seat, encodeGroups(gs)});
            return v;
        }
        for (const auto& gs : meldOptions(seat, 3)) add({kMeld, seat, encodeGroups(gs)});
        std::vector<Card> tried;
        for (Card c : hands_[static_cast<size_t>(seat)]) {
            if (hasCard(tried, c)) continue;
            tried.push_back(c);
            add({kDiscard, seat, {c}});
        }
        return v;
    }

    std::vector<int> standings() const override {
        std::vector<int> order(static_cast<size_t>(seats()));
        for (int s = 0; s < seats(); ++s) order[static_cast<size_t>(s)] = s;
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return sideScore(a) > sideScore(b); });
        return order;
    }

    std::vector<int> winners() const override {
        const auto st = standings();
        std::vector<int> w;
        for (int s : st)
            if (sideOf(s) == sideOf(st.front())) w.push_back(s);
        return w;
    }

    std::string resultText() const override {
        const auto st = standings();
        return sideName(sideOf(st[0])) + (sides_ == 2 && seats() == 4 ? " win with " : " wins with ") +
               std::to_string(sideScore(st[0])) + " points!";
    }
    std::string resultScore(int s) const override { return countOf(sideScore(s), "point"); }
    // Four players: a line a side.
    std::vector<ResultLine> resultLines() const override {
        if (seats() != 4) return Match::resultLines();
        std::vector<std::pair<std::vector<int>, std::string>> sides;
        for (int s : standings())
            if (s < 2) sides.push_back({{s, s + 2}, resultScore(s)});
        return resultSides(sides);
    }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int /*viewer*/) const override {
        std::vector<TutorialNote> t;
        const bool pairs = seats() == 4;
        t.push_back({std::string("Welcome to Canasta. ") +
                         (pairs ? "You and your partner (opposite you) play together against the other two. " : "") +
                         "You score by laying down melds: three or more cards of the same rank, like 9-9-9. Twos and "
                         "jokers are wild and can join a meld (at most three in one). A meld of seven cards is a "
                         "canasta, worth a big bonus. First side to " +
                         std::to_string(target()) + " wins.",
                     kPointNothing});
        t.push_back({"These are your cards, sorted by rank. Red threes never stay in your hand: they are laid out "
                     "at once for a bonus and you get another card.",
                     kZoneHand});
        t.push_back({"The stock: click it to draw" + std::string(drawCount() == 2 ? " two cards." : " a card."), kZStock});
        t.push_back({"The discard pile. Only its top card shows. Taking it is the big move in Canasta: you get the "
                     "whole pile, but you must meld its top card at once with cards from your hand.",
                     kZPile});
        t.push_back({std::string(pairs ? "Your side's" : "Your") +
                         " melds go here. Your opponents' melds go above. You can add cards only to your own "
                         "side's melds.",
                     kZMine});
        t.push_back({"A turn: draw (or take the pile), lay down or add to melds if you like (select cards, press Meld, "
                     "or click one of your melds), then discard one card (select it, press Discard). Your side's "
                     "first meld must be worth enough points: jokers 50, aces and twos 20, kings to eights 10, sevens "
                     "to fours 5.",
                     kPointButtons});
        t.push_back({"To go out (use up your cards) your side needs a canasta. The scores, what your first meld needs, "
                     "and whether the pile is frozen are shown here.",
                     kPointSidebar});
        t.push_back({"Every move is written here, newest at the bottom.", kPointLog});
        t.push_back({"This line always says what to do now. Rules shows the full rules at any time.", kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        const int side = sideOf(seat);
        const auto& hand = hands_[static_cast<size_t>(seat)];
        std::string t;
        const bool melded = sideMelded(side);
        const std::string need = std::to_string(minimum(side));
        if (phase_ == kDrawPhase) {
            t = "Your turn: draw from the stock (click it), or take the whole discard pile by clicking it. ";
            const Card top = pile_.empty() ? kNoCard : pile_.back();
            if (pile_.empty()) {
                t += "The pile is empty now. ";
            } else if (!canTakeTop()) {
                t += isWild(top) ? "The top card is wild, so nobody can take the pile now. "
                                 : "A black three is on top: it blocks the pile, so nobody can take it now. ";
            } else {
                const bool frozen = frozenFor(side);
                if (frozen) {
                    t += "The pile is frozen for you";
                    if (pileFrozen_) t += " (it has a wild card in it)";
                    else if (!melded) t += " (your side has not melded yet)";
                    t += ": you may take it only with two natural " + rankWord(rankOf(top)) +
                         " from your hand: select them, then click the pile. ";
                } else {
                    t += "The pile is not frozen: you may take it if you can meld its top card at once - with two " +
                         rankWord(rankOf(top)) + " from your hand, or one and a wild card, or by adding it to your "
                         "side's meld of that rank. Select the cards, then click the pile. ";
                }
                if (!melded)
                    t += "Your side has not melded yet, so the top card and your cards melded with it must be worth "
                         "at least " + need + " points (you may select more melds from your hand to make it up). ";
                t += takeOptions(seat).empty() ? "You can't take it this turn. "
                                               : "You CAN take it now - with " + std::to_string(pile_.size()) +
                                                     " cards in the pile that is a lot of cards! ";
            }
            if (stock_.empty()) t += "The stock is empty: drawing ends the hand.";
            return t;
        }
        const auto opts = meldOptions(seat, 2);
        if (!melded) {
            t = "Your side has not melded yet: your first meld (one or more melds put down together) must be worth at "
                "least " + need + " points. ";
            t += opts.empty() ? "You can't make that yet; keep pairs, they help you take the pile. "
                              : "You can make it now: select the cards and press Meld. ";
        } else {
            t = "You may lay down new melds (three or more of a rank, at least two of them natural, at most three "
                "wild) or add to your side's melds: select cards and press Meld, or click the meld. ";
            if (!opts.empty()) t += "You have something to meld right now. ";
        }
        const int c = canastas(side);
        t += c >= neededCanastas() ? "Your side has a canasta, so you may go out by using all your cards. "
                                   : "You can't go out yet (no canasta), so you must keep a card after your discard. ";
        t += "Then discard (select one card and press Discard, or click the pile): a black three is safe (it blocks the next player); avoid giving away a card the next "
             "player can add to their melds.";
        if (hand.size() <= 2) t += " You have few cards left.";
        return t;
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        if (phase_ == kDrawPhase) return chooseDraw(seat, level, rng);
        if (auto gs = chooseMeld(seat, level)) return {kMeld, seat, encodeGroups(*gs)};
        return {kDiscard, seat, {chooseDiscard(seat, level, rng)}};
    }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc;
        const int n = seats();
        const bool seated = viewer >= 0 && viewer < n;
        const int me = seated ? viewer : 0;
        std::vector<int> counts(static_cast<size_t>(n));
        std::vector<std::string> line2(static_cast<size_t>(n));
        for (int s = 0; s < n; ++s) {
            counts[static_cast<size_t>(s)] = static_cast<int>(hands_[static_cast<size_t>(s)].size());
            line2[static_cast<size_t>(s)] = countOf(static_cast<long long>(hands_[static_cast<size_t>(s)].size()), "card") +
                                            (s == dealer_ ? "  (dealer)" : "");
        }
        addTable(sc, viewer, n, counts, line2, waitingOn());

        Zone st;
        st.id = kZStock;
        st.lay = Lay::Pile;
        st.x = 262;
        st.y = 170;
        st.scale = 0.8f;
        st.label = "Stock";
        st.showEmpty = true;
        st.target = true;
        if (!stock_.empty()) st.cards.push_back(SceneCard{kNoCard, false});
        st.count = static_cast<int>(stock_.size());
        sc.zones.push_back(st);
        Zone pz;
        pz.id = kZPile;
        pz.lay = Lay::Pile;
        pz.x = 262;
        pz.y = 300;
        pz.scale = 0.8f;
        pz.label = pileFrozen_ ? "Frozen" : "Discards";
        pz.showEmpty = true;
        pz.target = true;
        for (Card c : pile_) pz.cards.push_back(SceneCard{c, true});
        if (!pz.cards.empty()) pz.cards.back().glow = pileFrozen_;
        sc.zones.push_back(pz);

        // Melds: the viewer's side below, the others above.
        const int mySide = sideOf(me);
        std::vector<int> others;
        for (int sd = 0; sd < sides_; ++sd)
            if (sd != mySide) others.push_back(sd);
        addSide(sc, mySide, 345, 324, 1035 - 345, 494 - 324, kZMine, seats() == 4 ? "Your side's melds" : "Your melds");
        const float w = (1035 - 345) / static_cast<float>(others.size());
        for (size_t i = 0; i < others.size(); ++i)
            addSide(sc, others[i], 345 + w * static_cast<float>(i), 150, w - 8, 300 - 150, kZTheirs + static_cast<int>(i),
                    sideName(others[i]) + "'s melds");

        if (seated) sc.zones.push_back(handZone(shownHand(me), nullptr, sel));

        const bool myTurn = seated && me == turn_ && phase_ != kOver;
        const auto chosen = seated ? selectedCards(sel, kZoneHand, shownHand(me)) : std::vector<Card>{};
        if (phase_ == kOver) {
            sc.prompt = resultText();
        } else if (!myTurn) {
            sc.prompt = "Waiting for " + seatName(turn_) + (phase_ == kDrawPhase ? " to draw." : " to play.");
        } else if (phase_ == kDrawPhase) {
            sc.prompt = stock_.empty() ? "The stock is empty: take the pile, or click the stock to end the hand."
                                       : "Draw from the stock, or select cards and click the pile to take it.";
        } else {
            sc.prompt = "Meld (select cards, press Meld or click your meld), then discard (or drop one card on the pile).";
            bool meldOk = false;
            if (!chosen.empty()) meldOk = isLegal({kMeld, me, encodeGroups(autoGroups(me, chosen, 0))});
            sc.buttons.push_back({kBtnMeld, "Meld", meldOk});
            sc.buttons.push_back({kBtnDiscard, "Discard", chosen.size() == 1 && isLegal({kDiscard, me, {chosen[0]}})});
        }
        if (myTurn) sc.buttons.push_back({kBtnView, std::string("Sort: ") + kViewNames[view_[static_cast<size_t>(me)]]});

        sc.sidebar.push_back("Hand " + std::to_string(handNo_) + "   (game to " + std::to_string(target()) + ")");
        for (int sd = 0; sd < sides_; ++sd) {
            int nat = 0, mixed = 0;
            for (int r = 3; r <= kAce; ++r) {
                const CMeld& m = melds_[static_cast<size_t>(sd)][static_cast<size_t>(r)];
                if (m.canasta()) (m.natural() ? nat : mixed)++;
            }
            std::string l = sideName(sd) + ": " + std::to_string(scores_[static_cast<size_t>(sd)]);
            if (nat + mixed) l += "  canastas " + std::to_string(nat + mixed);
            sc.sidebar.push_back(l);
        }
        sc.sidebar.push_back("");
        sc.sidebar.push_back(std::string("Pile: ") + (pileFrozen_ ? "frozen (wild card in it)" : "not frozen"));
        if (!sideMelded(mySide)) sc.sidebar.push_back("First meld needs " + std::to_string(minimum(mySide)) + " points");
        // How far the viewer's side is from going out.
        sc.sidebar.push_back(seated && phase_ != kOver ? "Canastas: " + std::to_string(std::min(canastas(mySide), neededCanastas())) + " of " +
                                                             std::to_string(neededCanastas()) + " to go out"
                                                       : "Go out with " + countOf(neededCanastas(), "canasta"));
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
            }
        };
        const auto shown = shownHand(viewer);
        const auto chosen = selectedCards(sel, kZoneHand, shown);
        if (p.kind == Pick::ButtonPick) {
            if (p.button == kBtnView) {
                act({kView, viewer, {(view_[static_cast<size_t>(viewer)] + 1) % kViews}});
                sel.clear();
            } else if (p.button == kBtnMeld && !chosen.empty()) {
                act({kMeld, viewer, encodeGroups(autoGroups(viewer, chosen, 0))});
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
        if (p.zone == kZPile && phase_ == kPlayPhase && chosen.size() == 1) {
            act({kDiscard, viewer, {chosen[0]}});
            return r;
        }
        if (p.zone == kZPile && phase_ == kDrawPhase && canTakeTop()) {
            act({kTakePile, viewer, encodeGroups(autoGroups(viewer, chosen, rankOf(pile_.back())))});
            return r;
        }
        const int side = sideOf(viewer);
        const int base = kZMeld + side * 20;
        if (p.zone >= base + 3 && p.zone <= base + kAce && phase_ == kPlayPhase && !chosen.empty()) {
            Group g;
            g.rank = p.zone - base;
            g.cards = chosen;
            act({kMeld, viewer, encodeGroups({g})});
        }
        return r;
    }

protected:
    void doApply(const Action& a) override {
        auto& hand = hands_[static_cast<size_t>(a.seat)];
        auto& known = known_[static_cast<size_t>(a.seat)];
        const int side = sideOf(a.seat);
        switch (a.type) {
        case kView: view_[static_cast<size_t>(a.seat)] = a.args[0]; return;
        case kDraw: {
            if (stock_.empty()) {
                say(seatName(a.seat) + " ends the hand: the stock is empty.");
                endHand(-1);
                return;
            }
            say(seatName(a.seat) + " draws from the stock.");
            for (int i = 0; i < drawCount() && !stock_.empty(); ++i)
                if (!drawOne(a.seat)) {
                    endHand(-1);
                    return;
                }
            startTurn(a.seat);
            phase_ = kPlayPhase;
            return;
        }
        case kTakePile: {
            std::vector<Group> gs;
            parseGroups(a.args, gs);
            const Card top = pile_.back();
            pile_.pop_back();
            startTurn(a.seat);
            gs[0].cards.push_back(top);
            hand.push_back(top); // played straight from the hand below
            const size_t taken = pile_.size() + 1;
            std::vector<Card> rest = pile_;
            pile_.clear();
            pileFrozen_ = false;
            for (Card c : rest) {
                if (isRedThree(c)) {
                    redThrees_[static_cast<size_t>(side)].push_back(c);
                } else {
                    hand.push_back(c);
                    known.push_back(c);
                }
            }
            say(seatName(a.seat) + " takes the pile (" + std::to_string(taken) + " cards) with the " + cardName(top) + ".");
            phase_ = kPlayPhase;
            playGroups(a.seat, gs);
            return;
        }
        case kMeld: {
            std::vector<Group> gs;
            parseGroups(a.args, gs);
            playGroups(a.seat, gs);
            return;
        }
        case kDiscard: {
            const Card c = a.args[0];
            removeCards(hand, {c});
            removeCards(known, {c});
            pile_.push_back(c);
            if (isWild(c)) pileFrozen_ = true;
            say(seatName(a.seat) + " discards the " + cardName(c) + (isWild(c) ? ": the pile is frozen." : "."));
            if (hand.empty() && canGoOut(side, canastas(side))) {
                say(seatName(a.seat) + " goes out!");
                endHand(a.seat);
                return;
            }
            meldedEarlier_[static_cast<size_t>(a.seat)] =
                meldedEarlier_[static_cast<size_t>(a.seat)] || meldedThisTurn_;
            turn_ = (turn_ + 1) % seats();
            phase_ = kDrawPhase;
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
    using SideMelds = std::array<CMeld, 15>; // by rank (3 for black threes, 4..14)

    // ---- State --------------------------------------------------------------
    int sides_ = 2;
    std::vector<std::vector<Card>> hands_, known_, redThrees_;
    std::vector<SideMelds> melds_;
    std::vector<Card> stock_, pile_;
    std::vector<int> scores_, view_;
    std::vector<bool> meldedEarlier_;
    bool pileFrozen_ = false, meldedThisTurn_ = false, addedToOld_ = false;
    unsigned startRanks_ = 0, newRanks_ = 0; // bit per rank: side melds at turn start, melds begun this turn
    Phase phase_ = kDrawPhase;
    int handNo_ = 0, dealer_ = 0, turn_ = 0;

    int sideOf(int seat) const { return seats() == 4 ? seat % 2 : seat; }
    std::string sideName(int side) const {
        if (seats() == 4) return seatName(side) + " & " + seatName(side + 2);
        return seatName(side);
    }
    int target() const {
        static const int v[] = {5000, 2500, 10000};
        return v[std::clamp(setup_.opt(kOptTarget), 0, 2)];
    }
    int drawCount() const { return seats() == 4 ? 1 : 2; }
    int neededCanastas() const { return seats() == 2 || setup_.opt(kOptGoOut) == 1 ? 2 : 1; }
    bool canGoOut(int /*side*/, int canastaCount) const { return canastaCount >= neededCanastas(); }
    int minimum(int side) const {
        const int s = scores_[static_cast<size_t>(side)];
        if (setup_.opt(kOptMinMeld) == 1) return 50;
        if (s < 0) return 15;
        if (s < 1500) return 50;
        if (s < 3000) return 90;
        return 120;
    }
    bool sideMelded(int side) const {
        for (int r = 3; r <= kAce; ++r)
            if (melds_[static_cast<size_t>(side)][static_cast<size_t>(r)].size() > 0) return true;
        return false;
    }
    int canastas(int side) const {
        int c = 0;
        for (int r = 4; r <= kAce; ++r) c += melds_[static_cast<size_t>(side)][static_cast<size_t>(r)].canasta();
        return c;
    }
    bool canTakeTop() const {
        if (pile_.empty()) return false;
        const Card t = pile_.back();
        return isNatural(t);
    }
    bool frozenFor(int side) const { return pileFrozen_ || !sideMelded(side) || setup_.opt(kOptPile) == 2; }

    // The stock is empty and the pile is open to this side with its top card
    // matching one of the side's melds: the player must take it.
    bool mustTake(int seat) const {
        const int side = sideOf(seat);
        if (!canTakeTop() || frozenFor(side)) return false;
        const CMeld& m = melds_[static_cast<size_t>(side)][static_cast<size_t>(rankOf(pile_.back()))];
        if (m.size() == 0) return false;
        if (setup_.opt(kOptPile) == 1 && m.canasta()) return false;
        Group g;
        g.rank = rankOf(pile_.back());
        return isLegal({kTakePile, seat, encodeGroups({g})});
    }

    bool anyMeldLeft(int seat) const { return !meldOptions(seat, 1).empty(); }

    // Checks a meld or a take of the pile (whose first group is played with
    // the top card). Fills the cards' points and the canastas after.
    struct PlayInfo {
        int points = 0, canastasAfter = 0;
        size_t handAfter = 0;
    };
    bool checkPlay(int seat, const std::vector<Group>& gs, bool take, PlayInfo* info) const {
        const int side = sideOf(seat);
        std::vector<Card> hand = hands_[static_cast<size_t>(seat)];
        const Card top = take ? pile_.back() : kNoCard;
        if (take && gs[0].rank != rankOf(top)) return false;
        unsigned ranks = 0;
        int points = take ? cardValue(top) : 0;
        SideMelds after = melds_[static_cast<size_t>(side)];
        bool black = false;
        for (size_t i = 0; i < gs.size(); ++i) {
            const Group& g = gs[i];
            if (g.rank < 3 || g.rank > kAce || (ranks >> g.rank & 1u)) return false;
            ranks |= 1u << g.rank;
            const bool withTop = take && i == 0;
            if (g.cards.empty() && !withTop) return false;
            if (!removeCards(hand, g.cards)) return false;
            CMeld& m = after[static_cast<size_t>(g.rank)];
            const bool existed = m.size() > 0;
            int handNat = 0;
            for (Card c : g.cards) {
                points += cardValue(c);
                if (isWild(c)) {
                    if (g.rank == 3) return false;
                    m.wild.push_back(c);
                } else if (rankOf(c) == g.rank) {
                    if (g.rank == 3 && !isBlackThree(c)) return false;
                    m.nat.push_back(c);
                    ++handNat;
                } else {
                    return false;
                }
            }
            if (withTop) m.nat.push_back(top);
            if (static_cast<int>(m.wild.size()) > 3 || m.size() < 3 || m.nat.size() < 2) return false;
            if (g.rank == 3) {
                black = true;
                if (existed || m.size() > 4) return false;
            }
            if (withTop) {
                // How the top card may be taken.
                const bool frozen = frozenFor(side);
                const int rule = setup_.opt(kOptPile);
                if (frozen || rule == 1) {
                    // Two natural cards of its rank from the hand (or, unfrozen,
                    // the matching meld - but never onto a canasta when restricted).
                    if (handNat < 2) {
                        if (frozen || !existed || melds_[static_cast<size_t>(side)][static_cast<size_t>(g.rank)].canasta())
                            return false;
                    }
                } else {
                    // A natural and a wild, two naturals, or the side's meld.
                    if (!existed && handNat < 1) return false;
                }
            }
        }
        int cAfter = 0;
        for (int r = 4; r <= kAce; ++r) cAfter += after[static_cast<size_t>(r)].canasta();
        size_t handAfter = hand.size();
        if (take) {
            // The rest of the pile joins the hand (red threes excepted).
            for (size_t i = 0; i + 1 < pile_.size(); ++i) handAfter += !isRedThree(pile_[i]);
        }
        const bool goingOut = handAfter <= 1;
        if (goingOut && !canGoOut(side, cAfter)) return false;
        if (black && !goingOut) return false;
        if (!sideMelded(side)) {
            // The first meld: enough points (the top card and the cards from
            // the hand only), unless the whole hand goes down with a canasta.
            const bool splash = !take && goingOut && cAfter > 0;
            if (points < minimum(side) && !splash) return false;
        }
        if (info) {
            info->points = points;
            info->canastasAfter = cAfter;
            info->handAfter = handAfter;
        }
        return true;
    }

    void startTurn(int seat) {
        meldedThisTurn_ = false;
        addedToOld_ = false;
        newRanks_ = 0;
        startRanks_ = 0;
        const int side = sideOf(seat);
        for (int r = 3; r <= kAce; ++r)
            if (melds_[static_cast<size_t>(side)][static_cast<size_t>(r)].size() > 0) startRanks_ |= 1u << r;
    }

    // Draws one card; red threes are laid out and replaced. False if the
    // stock ran out on a red three (the hand ends).
    bool drawOne(int seat) {
        auto& hand = hands_[static_cast<size_t>(seat)];
        while (!stock_.empty()) {
            const Card c = stock_.back();
            stock_.pop_back();
            if (isRedThree(c)) {
                redThrees_[static_cast<size_t>(sideOf(seat))].push_back(c);
                say(seatName(seat) + " draws the " + cardName(c) + " and lays it out.");
                if (stock_.empty()) return false;
                continue;
            }
            hand.push_back(c);
            say("Drawn: the " + cardName(c) + ".", seat); // only the player sees which card
            return true;
        }
        return true;
    }

    void playGroups(int seat, const std::vector<Group>& gs) {
        const int side = sideOf(seat);
        auto& hand = hands_[static_cast<size_t>(seat)];
        auto& known = known_[static_cast<size_t>(seat)];
        std::string what;
        for (const Group& g : gs) {
            CMeld& m = melds_[static_cast<size_t>(side)][static_cast<size_t>(g.rank)];
            const bool existed = m.size() > 0;
            const bool wasCanasta = m.canasta();
            for (Card c : g.cards) {
                removeCards(hand, {c});
                removeCards(known, {c});
                (isWild(c) ? m.wild : m.nat).push_back(c);
            }
            if (existed && (startRanks_ >> g.rank & 1u)) addedToOld_ = true;
            if (!existed) newRanks_ |= 1u << g.rank;
            what += (what.empty() ? "" : "; ") + std::to_string(g.cards.size()) + " card" + (g.cards.size() == 1 ? "" : "s") +
                    (existed ? " to the " : " as ") + rankWord(g.rank);
            if (!wasCanasta && m.canasta())
                say(sideName(side) + (seats() == 4 ? " complete a " : " completes a ") +
                    (m.natural() ? "natural" : "mixed") + " canasta of " + rankWord(g.rank) + "!");
        }
        meldedThisTurn_ = true;
        say(seatName(seat) + " melds " + what + ".");
        if (hand.empty() && canGoOut(side, canastas(side))) {
            say(seatName(seat) + " goes out!");
            endHand(seat);
        }
    }

    static std::string rankWord(int r) {
        static const char* n[] = {"", "", "twos", "threes", "fours", "fives", "sixes", "sevens", "eights", "nines",
                                  "tens", "jacks", "queens", "kings", "aces"};
        return r >= 0 && r <= 14 ? n[r] : "?";
    }

    std::vector<Card> shownHand(int s) const {
        const auto& h = hands_[static_cast<size_t>(s)];
        if (view_[static_cast<size_t>(s)] == 1) return sortedHand(h, kAce);
        // By rank, aces high; wild cards (twos, jokers) at the right.
        std::vector<Card> v = h;
        auto key = [](Card c) {
            if (isJoker(c)) return 2000;
            if (rankOf(c) == 2) return 1000 + suitOf(c);
            return rankOf(c) * 10 + suitOf(c);
        };
        std::stable_sort(v.begin(), v.end(), [&](Card a, Card b) { return key(a) < key(b); });
        return v;
    }

    // One side's melds in the rectangle: the side's name over its first meld
    // (or "... go here" while it has none), and its red threes apart at the
    // right end of the first row, labelled.
    void addSide(Scene& sc, int side, float x, float y, float w, float h, int labelZone, const std::string& label) const {
        const SideMelds& ms = melds_[static_cast<size_t>(side)];
        std::vector<int> ranks, cnt;
        std::vector<bool> pile;
        for (int r = kAce; r >= 3; --r)
            if (ms[static_cast<size_t>(r)].size() > 0) {
                ranks.push_back(r);
                cnt.push_back(ms[static_cast<size_t>(r)].size());
                pile.push_back(ms[static_cast<size_t>(r)].canasta());
            }
        const float labelH = 20;
        const auto& r3 = redThrees_[static_cast<size_t>(side)];
        if (!r3.empty()) {
            // Fanned as wide as a fan goes (Lay::Fan), at the melds' largest scale.
            const float r3w = rummy::meldWidth(static_cast<int>(r3.size()), 0.6f, false, rummy::kWideStep);
            Zone z = rummy::meldZone(kZMeld + side * 20 + 1, r3, {x + w - r3w, y + labelH, r3w}, 0.6f);
            z.label = "Red 3s";
            sc.zones.push_back(z);
            w -= r3w + 24;
        }
        Zone lz; // where the label points before any melds (tutorial)
        lz.id = labelZone;
        lz.lay = Lay::Row;
        lz.x = x + w / 2 - 36;
        lz.y = y + labelH;
        if (ranks.empty()) lz.label = label + " go here";
        sc.zones.push_back(lz);
        if (ranks.empty()) return;
        std::vector<rummy::Placed> at;
        const float scale = rummy::packMelds(cnt, pile, x, y, w, h, at, 0.6f, 0.3f, labelH);
        for (size_t i = 0; i < ranks.size(); ++i) {
            const int r = ranks[i];
            const CMeld& m = ms[static_cast<size_t>(r)];
            std::vector<Card> cs = m.nat;
            cs.insert(cs.end(), m.wild.begin(), m.wild.end());
            Zone z = rummy::meldZone(kZMeld + side * 20 + r, cs, at[i], scale);
            z.target = true;
            if (i == 0) z.label = label;
            if (m.canasta()) {
                // A closed canasta: a natural card of its rank on top, with a
                // gold edge if the canasta is natural (no wild cards).
                z.lay = Lay::Pile;
                z.cards.clear();
                SceneCard topCard{m.nat.back(), true};
                topCard.glow = m.natural();
                for (int k = 0; k < m.size(); ++k) z.cards.push_back(topCard);
                z.count = m.size();
            }
            sc.zones.push_back(z);
        }
    }

    void startHand(const rummy::TestDeal* test) {
        const int n = seats();
        ++handNo_;
        if (!test && handNo_ > 1) dealer_ = (dealer_ + 1) % n;
        hands_.assign(static_cast<size_t>(n), {});
        known_.assign(static_cast<size_t>(n), {});
        redThrees_.assign(static_cast<size_t>(sides_), {});
        melds_.assign(static_cast<size_t>(sides_), SideMelds{});
        meldedEarlier_.assign(static_cast<size_t>(n), false);
        pileFrozen_ = false;
        if (test) {
            for (size_t s = 0; s < test->hands.size() && s < hands_.size(); ++s) hands_[s] = test->hands[s];
            pile_ = test->discard;
            stock_ = test->stock;
            for (Card c : pile_) pileFrozen_ = pileFrozen_ || isWild(c) || isRedThree(c);
        } else {
            std::vector<Card> deck = makeDeck(2, 4);
            rng_.shuffle(deck);
            const int each = n == 4 ? 11 : n == 3 ? 13 : 15;
            size_t k = 0;
            for (int i = 0; i < each; ++i)
                for (int j = 1; j <= n; ++j) hands_[static_cast<size_t>((dealer_ + j) % n)].push_back(deck[k++]);
            stock_.assign(deck.begin() + static_cast<long>(k), deck.end());
            std::reverse(stock_.begin(), stock_.end()); // the next card dealt is on top
            // The first card of the pile: wild cards and red threes freeze it
            // and another card is turned.
            pile_.clear();
            while (!stock_.empty()) {
                const Card c = stock_.back();
                stock_.pop_back();
                pile_.push_back(c);
                if (isWild(c) || isRedThree(c)) {
                    pileFrozen_ = true;
                    continue;
                }
                break;
            }
        }
        say("Hand " + std::to_string(handNo_) + ": " + seatName(dealer_) + " deals." +
            (pileFrozen_ ? " A wild card or red three was turned up: the pile is frozen." : ""));
        // Red threes dealt are laid out and replaced, in turn from the dealer's left.
        for (int j = 1; j <= n; ++j) {
            const int s = (dealer_ + j) % n;
            auto& h = hands_[static_cast<size_t>(s)];
            for (size_t i = 0; i < h.size();) {
                if (isRedThree(h[i]) && !stock_.empty()) {
                    redThrees_[static_cast<size_t>(sideOf(s))].push_back(h[i]);
                    say(seatName(s) + " lays out the " + cardName(h[i]) + ".");
                    h[i] = stock_.back();
                    stock_.pop_back();
                    continue; // look at the replacement too
                }
                ++i;
            }
        }
        turn_ = (dealer_ + 1) % n;
        phase_ = kDrawPhase;
        startTurn(turn_);
    }

    void endHand(int out) {
        std::ostringstream sum;
        sum << "End of hand " << handNo_ << ": "
            << (out >= 0 ? seatName(out) + " went out" : std::string("the stock ran out")) << ".\n\n";
        const bool concealed = out >= 0 && !meldedEarlier_[static_cast<size_t>(out)] && !addedToOld_ &&
                               [&] {
                                   for (int r = 4; r <= kAce; ++r)
                                       if ((newRanks_ >> r & 1u) &&
                                           melds_[static_cast<size_t>(sideOf(out))][static_cast<size_t>(r)].canasta())
                                           return true;
                                   return false;
                               }();
        for (int sd = 0; sd < sides_; ++sd) {
            const auto [total, text] = handScore(sd, out, concealed);
            scores_[static_cast<size_t>(sd)] += total;
            // The result first, then how it is made up (on its own lines).
            sum << sideName(sd) << ": " << (total >= 0 ? "+" : "") << total << "  (total "
                << scores_[static_cast<size_t>(sd)] << ")\n"
                << text << "\n";
        }
        say("Hand " + std::to_string(handNo_) + " is over.");
        int top = -1 << 30, tops = 0;
        for (int sd = 0; sd < sides_; ++sd) top = std::max(top, scores_[static_cast<size_t>(sd)]);
        for (int sd = 0; sd < sides_; ++sd) tops += scores_[static_cast<size_t>(sd)] == top;
        if (top >= target() && tops == 1) {
            phase_ = kOver;
            sum << "\n" << resultText();
            say(resultText());
            pause(sum.str());
            return;
        }
        if (top >= target()) sum << "\nThe top score is tied: one more hand.";
        pause(sum.str());
        startHand(nullptr);
    }

public:
    // A side's score for the hand, with the breakdown.
    std::pair<int, std::string> handScore(int sd, int out, bool concealed) const {
        int bonus = 0, cards = 0, inHand = 0, red = 0;
        const SideMelds& ms = melds_[static_cast<size_t>(sd)];
        int nat = 0, mixed = 0;
        for (int r = 3; r <= kAce; ++r) {
            const CMeld& m = ms[static_cast<size_t>(r)];
            for (Card c : m.nat) cards += cardValue(c);
            for (Card c : m.wild) cards += cardValue(c);
            if (r >= 4 && m.canasta()) (m.natural() ? nat : mixed)++;
        }
        bonus += nat * 500 + mixed * 300;
        const int threes = static_cast<int>(redThrees_[static_cast<size_t>(sd)].size());
        red = threes * 100 + (threes == 4 ? 400 : 0);
        if (!sideMelded(sd)) red = -red;
        int outBonus = 0;
        if (out >= 0 && sideOf(out) == sd) outBonus = concealed ? 200 : 100;
        for (int s = 0; s < seats(); ++s)
            if (sideOf(s) == sd)
                for (Card c : hands_[static_cast<size_t>(s)]) inHand += isRedThree(c) ? 100 : cardValue(c);
        const int total = bonus + cards + red + outBonus - inHand;
        // "   melds 870, canastas 800, red threes 100" and, on a second line
        // when there is more, "   going out 100, in hand -75" (no part
        // that is 0 except the melds).
        std::vector<std::string> parts{"melds " + std::to_string(cards)};
        if (nat + mixed) parts.push_back("canastas " + std::to_string(nat * 500 + mixed * 300));
        if (threes) parts.push_back("red threes " + std::to_string(red));
        if (outBonus) parts.push_back(concealed ? "out concealed 200" : "going out 100");
        if (inHand) parts.push_back("in hand -" + std::to_string(inHand));
        std::string t;
        for (size_t i = 0; i < parts.size(); ++i)
            t += (i == 0 ? "   " : i % 3 == 0 ? "\n   " : ", ") + parts[i];
        return {total, t};
    }

private:
    // ---- Choices for the screen and the computer players ----------------------

    // Groups for the selected cards: naturals by rank, wild cards where a meld
    // needs them, the rest with the top card's group (topRank) or the
    // biggest meld.
    std::vector<Group> autoGroups(int seat, const std::vector<Card>& chosen, int topRank) const {
        const SideMelds& ms = melds_[static_cast<size_t>(sideOf(seat))];
        std::vector<Group> gs;
        auto groupFor = [&](int r) -> Group& {
            for (Group& g : gs)
                if (g.rank == r) return g;
            gs.push_back(Group{r, {}});
            return gs.back();
        };
        if (topRank) groupFor(topRank);
        std::vector<Card> wilds;
        for (Card c : chosen) {
            if (isWild(c)) wilds.push_back(c);
            else groupFor(rankOf(c)).cards.push_back(c);
        }
        auto natCount = [&](const Group& g) {
            int k = static_cast<int>(ms[static_cast<size_t>(g.rank)].nat.size()) + (g.rank == topRank ? 1 : 0);
            for (Card c : g.cards) k += !isWild(c);
            return k;
        };
        auto wildCount = [&](const Group& g) {
            int k = static_cast<int>(ms[static_cast<size_t>(g.rank)].wild.size());
            for (Card c : g.cards) k += isWild(c);
            return k;
        };
        // Wild cards where a meld is short of three.
        for (Group& g : gs) {
            if (g.rank == 3) continue;
            while (!wilds.empty() && natCount(g) + wildCount(g) < 3 && wildCount(g) < 3) {
                g.cards.push_back(wilds.back());
                wilds.pop_back();
            }
        }
        // The rest: the top card's group, or the meld with the most naturals.
        while (!wilds.empty()) {
            Group* best = nullptr;
            for (Group& g : gs)
                if (g.rank != 3 && wildCount(g) < 3 &&
                    (!best || (g.rank == topRank) > (best->rank == topRank) ||
                     ((g.rank == topRank) == (best->rank == topRank) && natCount(g) > natCount(*best))))
                    best = &g;
            if (!best) break;
            best->cards.push_back(wilds.back());
            wilds.pop_back();
        }
        if (!wilds.empty() && !gs.empty()) gs.back().cards.insert(gs.back().cards.end(), wilds.begin(), wilds.end());
        return gs;
    }

    // Melds from the hand worth at least `need` points (for a first meld), from
    // natural groups first, wild cards only as needed.
    std::optional<std::vector<Group>> firstMeld(const std::vector<Card>& hand, int need, int skipRank,
                                                std::vector<Group> base, int basePoints) const {
        std::array<std::vector<Card>, 15> byRank;
        std::vector<Card> wilds;
        for (Card c : hand) {
            if (isWild(c)) wilds.push_back(c);
            else if (isNatural(c) && rankOf(c) != skipRank) byRank[static_cast<size_t>(rankOf(c))].push_back(c);
        }
        std::sort(wilds.begin(), wilds.end(), [](Card a, Card b) { return cardValue(a) < cardValue(b); });
        int pts = basePoints;
        std::vector<int> order;
        for (int r = kAce; r >= 4; --r)
            if (byRank[static_cast<size_t>(r)].size() >= 3) order.push_back(r);
        for (int r : order) {
            if (pts >= need) break;
            Group g{r, byRank[static_cast<size_t>(r)]};
            for (Card c : g.cards) pts += cardValue(c);
            base.push_back(g);
        }
        // Pairs with a wild card.
        for (int r = kAce; r >= 4 && pts < need && !wilds.empty(); --r)
            if (byRank[static_cast<size_t>(r)].size() == 2) {
                Group g{r, byRank[static_cast<size_t>(r)]};
                g.cards.push_back(wilds.front());
                for (Card c : g.cards) pts += cardValue(c);
                wilds.erase(wilds.begin());
                base.push_back(g);
            }
        // More wild cards onto groups that have room.
        for (Group& g : base) {
            int w = 0;
            for (Card c : g.cards) w += isWild(c);
            while (pts < need && !wilds.empty() && w < 3 && g.rank != 3 && !g.cards.empty()) {
                g.cards.push_back(wilds.back());
                pts += cardValue(wilds.back());
                wilds.pop_back();
                ++w;
            }
        }
        if (pts < need || base.empty()) return std::nullopt;
        return base;
    }

    // Ways to take the pile (the first group goes with the top card).
    std::vector<std::vector<Group>> takeOptions(int seat) const {
        std::vector<std::vector<Group>> out;
        if (!canTakeTop() || phase_ != kDrawPhase) return out;
        const int side = sideOf(seat);
        const auto& hand = hands_[static_cast<size_t>(seat)];
        const int t = rankOf(pile_.back());
        std::vector<Card> nats, wilds;
        for (Card c : hand) {
            if (isWild(c)) wilds.push_back(c);
            else if (rankOf(c) == t) nats.push_back(c);
        }
        std::vector<Group> firsts;
        firsts.push_back(Group{t, {}});
        if (nats.size() >= 2) firsts.push_back(Group{t, {nats[0], nats[1]}});
        if (!nats.empty() && !wilds.empty()) firsts.push_back(Group{t, {nats[0], wilds[0]}});
        if (nats.size() >= 2) firsts.push_back(Group{t, nats});
        for (const Group& f : firsts) {
            std::vector<Group> gs{f};
            const Action a{kTakePile, seat, encodeGroups(gs)};
            if (isLegal(a)) {
                out.push_back(gs);
                continue;
            }
            if (!sideMelded(side)) {
                // Add melds from the hand to reach the minimum.
                std::vector<Card> rest = hand;
                removeCards(rest, f.cards);
                int pts = cardValue(pile_.back());
                for (Card c : f.cards) pts += cardValue(c);
                if (auto more = firstMeld(rest, minimum(side), t, gs, pts)) {
                    if (isLegal({kTakePile, seat, encodeGroups(*more)})) out.push_back(*more);
                }
            }
        }
        return out;
    }

    // Melds the computer players consider (and legalActions lists).
    // style: 1 any, 2 sensible, 3 expert.
    std::vector<std::vector<Group>> meldOptions(int seat, int style) const {
        std::vector<std::vector<Group>> out;
        if (phase_ != kPlayPhase) return out;
        const int side = sideOf(seat);
        const auto& hand = hands_[static_cast<size_t>(seat)];
        const SideMelds& ms = melds_[static_cast<size_t>(side)];
        auto tryAdd = [&](const std::vector<Group>& gs) {
            if (isLegal({kMeld, seat, encodeGroups(gs)})) out.push_back(gs);
        };
        if (!sideMelded(side)) {
            if (auto gs = firstMeld(hand, minimum(side), 0, {}, 0)) tryAdd(*gs);
            return out;
        }
        std::array<std::vector<Card>, 15> byRank;
        std::vector<Card> wilds, blacks;
        for (Card c : hand) {
            if (isWild(c)) wilds.push_back(c);
            else if (isNatural(c)) byRank[static_cast<size_t>(rankOf(c))].push_back(c);
            else if (isBlackThree(c)) blacks.push_back(c);
        }
        // Naturals onto the side's melds, and new natural melds.
        for (int r = 4; r <= kAce; ++r) {
            const auto& v = byRank[static_cast<size_t>(r)];
            if (v.empty()) continue;
            if (ms[static_cast<size_t>(r)].size() > 0 || v.size() >= 3) tryAdd({Group{r, v}});
        }
        // Wild cards: onto a meld (to finish a canasta; Normal also onto a
        // meld of five or six), or with a pair (not the Expert: it keeps pairs
        // for taking the pile).
        if (!wilds.empty()) {
            for (int r = 4; r <= kAce; ++r) {
                const CMeld& m = ms[static_cast<size_t>(r)];
                if (m.size() > 0 && m.wild.size() < 3 && !m.canasta()) {
                    const int room = 3 - static_cast<int>(m.wild.size());
                    const int k = std::min({room, static_cast<int>(wilds.size()), 7 - m.size()});
                    if (m.size() + k >= 7 || (style <= 2 && m.size() >= 5))
                        tryAdd({Group{r, std::vector<Card>(wilds.begin(), wilds.begin() + std::max(1, k))}});
                }
                if (style <= 2 && byRank[static_cast<size_t>(r)].size() == 2 && m.size() == 0)
                    tryAdd({Group{r, {byRank[static_cast<size_t>(r)][0], byRank[static_cast<size_t>(r)][1], wilds[0]}}});
            }
        }
        // Black threes, only when going out.
        if (blacks.size() >= 3) tryAdd({Group{3, blacks}});
        // Going out: every card, or every card but one (then discarded).
        if (canastasIfAll(seat) >= neededCanastas() || canastas(side) + 1 >= neededCanastas()) {
            if (auto gs = groupsFrom(seat, hand)) tryAdd(*gs);
            std::vector<Card> tried;
            for (Card c : hand) {
                if (hasCard(tried, c)) continue;
                tried.push_back(c);
                std::vector<Card> rest = hand;
                removeCards(rest, {c});
                if (auto gs = groupsFrom(seat, rest)) tryAdd(*gs);
            }
        }
        return out;
    }

    // Rough upper bound used only to skip pointless going-out searches.
    int canastasIfAll(int seat) const {
        const SideMelds& ms = melds_[static_cast<size_t>(sideOf(seat))];
        int count[15] = {}, wild = 0, c = 0;
        for (Card x : hands_[static_cast<size_t>(seat)]) {
            if (isWild(x)) ++wild;
            else if (!isJoker(x)) ++count[rankOf(x)];
        }
        for (int r = 4; r <= kAce; ++r) c += ms[static_cast<size_t>(r)].size() + count[r] + std::min(wild, 3) >= 7;
        return c;
    }

    // All the given cards as melds of the seat's side: naturals by rank, black
    // threes together, wild cards where they are needed, then wherever there
    // is room. None if some card can't be placed.
    std::optional<std::vector<Group>> groupsFrom(int seat, const std::vector<Card>& cards) const {
        if (cards.empty()) return std::nullopt;
        const SideMelds& ms = melds_[static_cast<size_t>(sideOf(seat))];
        std::vector<Group> gs;
        std::vector<Card> wilds;
        for (Card c : cards) {
            if (isWild(c)) {
                wilds.push_back(c);
                continue;
            }
            if (isRedThree(c)) return std::nullopt;
            const int r = rankOf(c);
            Group* g = nullptr;
            for (Group& x : gs)
                if (x.rank == r) g = &x;
            if (!g) gs.push_back(Group{r, {}}), g = &gs.back();
            g->cards.push_back(c);
        }
        auto wildIn = [&](const Group& g) {
            int w = static_cast<int>(ms[static_cast<size_t>(g.rank)].wild.size());
            for (Card c : g.cards) w += isWild(c);
            return w;
        };
        for (Group& g : gs) {
            if (g.rank == 3) continue;
            while (ms[static_cast<size_t>(g.rank)].size() + static_cast<int>(g.cards.size()) < 3 && !wilds.empty() && wildIn(g) < 3) {
                g.cards.push_back(wilds.back());
                wilds.pop_back();
            }
        }
        for (Group& g : gs)
            while (!wilds.empty() && g.rank != 3 && wildIn(g) < 3) {
                g.cards.push_back(wilds.back());
                wilds.pop_back();
            }
        if (!wilds.empty()) {
            // Onto a meld already on the table with room.
            for (int r = 4; r <= kAce && !wilds.empty(); ++r) {
                const CMeld& m = ms[static_cast<size_t>(r)];
                bool inGs = false;
                for (const Group& g : gs) inGs = inGs || g.rank == r;
                if (m.size() == 0 || inGs) continue;
                Group g{r, {}};
                while (!wilds.empty() && static_cast<int>(m.wild.size() + g.cards.size()) < 3) {
                    g.cards.push_back(wilds.back());
                    wilds.pop_back();
                }
                if (!g.cards.empty()) gs.push_back(g);
            }
        }
        if (!wilds.empty() || gs.empty()) return std::nullopt;
        return gs;
    }

    int groupsPoints(const std::vector<Group>& gs) const {
        int p = 0;
        for (const Group& g : gs)
            for (Card c : g.cards) p += cardValue(c);
        return p;
    }

    Action chooseDraw(int seat, int level, tabletop::Rng& rng) const {
        const auto opts = takeOptions(seat);
        if (!opts.empty()) {
            const int pileSize = static_cast<int>(pile_.size());
            // Beginners take only small piles they can meld from plainly.
            // Beginners often don't see the chance (and never for a small pile).
            bool sees = level >= 2 || (pileSize >= 4 && rng.below(2) == 0);
            // Drawing two from the stock is worth more than a tiny pile.
            if (level >= 2 && drawCount() == 2 && pileSize < 3) sees = false;
            if (sees || stock_.empty()) {
                // The option that spends the fewest wild cards.
                const std::vector<Group>* best = nullptr;
                int bestWilds = 99;
                for (const auto& gs : opts) {
                    int w = 0;
                    for (const Group& g : gs)
                        for (Card c : g.cards) w += isWild(c);
                    if (level <= 1) w = 0;
                    if (w < bestWilds) bestWilds = w, best = &gs;
                }
                // Expert: a one-card pile is not worth spending a wild card on.
                if (!(level >= 3 && pileSize <= 2 && bestWilds > 0 && !stock_.empty()))
                    return {kTakePile, seat, encodeGroups(*best)};
            }
        }
        if (stock_.empty() && mustTake(seat)) {
            Group g{rankOf(pile_.back()), {}};
            return {kTakePile, seat, encodeGroups({g})};
        }
        return {kDraw, seat, {}};
    }

    std::optional<std::vector<Group>> chooseMeld(int seat, int level) const {
        const int side = sideOf(seat);
        const auto opts = meldOptions(seat, level >= 3 && seats() == 4 ? 3 : 2);
        if (opts.empty()) return std::nullopt;
        // Going out first, when allowed.
        const auto& hand = hands_[static_cast<size_t>(seat)];
        for (const auto& gs : opts) {
            size_t used = 0;
            for (const Group& g : gs) used += g.cards.size();
            if (hand.size() - used <= 1) return gs;
        }
        if (!sideMelded(side)) {
            // Beginners meld as soon as they can; the others wait a little
            // when the first meld would use most of the hand.
            const auto& gs = opts[0];
            size_t used = 0;
            for (const Group& g : gs) used += g.cards.size();
            if (level >= 2 && hand.size() - used < 3 && canastas(side) == 0) return std::nullopt;
            return gs;
        }
        // The rest one meld at a time; experts keep a pair for the pile.
        for (const auto& gs : opts) {
            if (gs.size() != 1) continue;
            const Group& g = gs[0];
            size_t used = g.cards.size();
            if (hand.size() - used < 2 && canastas(side) < neededCanastas()) continue;
            if (level >= 3 && seats() == 4 && hand.size() - used < 3 && canastas(side) < neededCanastas()) continue;
            return gs;
        }
        return std::nullopt;
    }

    Card chooseDiscard(int seat, int level, tabletop::Rng& rng) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        const int side = sideOf(seat);
        std::vector<Card> cands;
        for (Card c : hand)
            if (isLegal({kDiscard, seat, {c}})) cands.push_back(c);
        if (cands.empty()) return hand.front();
        if (level <= 1) {
            std::vector<Card> plain;
            for (Card c : cands)
                if (!isWild(c)) plain.push_back(c);
            if (plain.empty()) plain = cands;
            return plain[static_cast<size_t>(rng.below(static_cast<int>(plain.size())))];
        }
        const int next = (seat + 1) % seats();
        const int nextSide = sideOf(next);
        int count[15] = {};
        for (Card c : hand)
            if (!isJoker(c)) ++count[rankOf(c)];
        Card best = cands[0];
        int bestScore = 1 << 30;
        for (Card c : cands) {
            int sc = 0;
            if (isWild(c)) sc += 500;
            else if (isBlackThree(c)) sc -= 60; // blocks the next player
            else {
                const int r = rankOf(c);
                sc += count[r] * 40; // keep pairs and sets
                if (melds_[static_cast<size_t>(side)][static_cast<size_t>(r)].size() > 0) sc += 80; // ours to add to
                // The next player's side could take the pile with it.
                if (melds_[static_cast<size_t>(nextSide)][static_cast<size_t>(r)].size() > 0 && !pileFrozen_)
                    sc += level >= 3 ? 150 + static_cast<int>(pile_.size()) * 10 : 100;
                if (level >= 3) {
                    // Cards the next player threw away are safer; ones they took are not.
                    for (Card d : pile_)
                        if (!isJoker(d) && rankOf(d) == r) sc -= 8;
                    for (Card k : known_[static_cast<size_t>(next)])
                        if (!isJoker(k) && rankOf(k) == r) sc += 60;
                }
                sc -= cardValue(c) / 5; // high singles cost more if caught
            }
            if (sc < bestScore) bestScore = sc, best = c;
        }
        return best;
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Canasta>(s); }

} // namespace

namespace rummy {
std::unique_ptr<Match> makeCanastaTest(const Setup& s, const TestDeal& d) { return std::make_unique<Canasta>(s, &d); }
int canastaTestScore(const Match& m, int seat) {
    const auto* g = dynamic_cast<const Canasta*>(&m);
    return g ? g->sideScore(seat) : 0;
}
} // namespace rummy

const GameInfo& canastaInfo() {
    static const GameInfo info{
        "canasta",
        "Canasta",
        "Rummy",
        "Partners build melds of seven with two packs.",
        2,
        4,
        4,
        false,
        {
            {"target", "Game length", "The score that wins the game.", {"5000", "2500", "10000"}, 0},
            {"pile", "Taking the pile",
             "What you need to take the discard pile when it is not frozen.",
             {"A pair, a card and a wild, or your meld", "A pair, or your meld (not a canasta)", "Always a natural pair"},
             0},
            {"minmeld", "First meld", "Points a side's first meld needs.", {"By score: 15 / 50 / 90 / 120", "Always 50"},
             0},
            {"goout", "Going out", "Canastas a side needs before a player may go out.",
             {"One (two for 2 players)", "Two"}, 0},
        },
        &create,
        2, // you play first and can make your first meld after drawing
    };
    return info;
}

} // namespace ct
