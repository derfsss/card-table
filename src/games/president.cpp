// President (docs/rules/president.md): 3-7 players, climbing: beat the last
// play with a higher set of the same size, or pass; first out is President.
#include <algorithm>
#include <sstream>

#include "cards/table.hpp"
#include "families/shedding/shedding.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using shedding::listCards;

enum Opt { kOptTwos, kOptJokers, kOptExchange, kOptPassing, kOptLength };
enum ActType { kPlay = 0, kPass = 1, kGive = 2 };
enum Phase { kExchange, kPlaying, kOver };
enum ZoneId { kZoneTrick = 1 };
enum ButtonId { kBtnPlay = 1, kBtnPass = 2, kBtnGive = 3 };

class President : public Match {
public:
    explicit President(const Setup& s) : Match(s) {
        scores_.assign(static_cast<size_t>(seats()), 0);
        startHand();
    }
    President(const Setup& s, const shedding::Position& p) : Match(s) {
        const int n = seats();
        scores_ = p.scores.empty() ? std::vector<int>(static_cast<size_t>(n), 0) : p.scores;
        handNo_ = 1;
        hands_ = p.hands;
        hands_.resize(static_cast<size_t>(n));
        resetHandState();
        turn_ = leader_ = lastSeat_ = p.turn;
        phase_ = kPlaying;
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<President>(*this); }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        std::vector<int> w;
        if (phase_ == kExchange) {
            for (int s = 0; s < seats(); ++s)
                if (owed_[static_cast<size_t>(s)] > 0) w.push_back(s);
        } else if (phase_ == kPlaying) {
            w.push_back(turn_);
        }
        return w;
    }

    bool isLegal(const Action& a) const override {
        if (a.seat < 0 || a.seat >= seats()) return false;
        const auto& hand = hands_[static_cast<size_t>(a.seat)];
        std::vector<Card> cs(a.args.begin(), a.args.end());
        switch (a.type) {
        case kGive:
            return phase_ == kExchange && owed_[static_cast<size_t>(a.seat)] > 0 &&
                   static_cast<int>(cs.size()) == owed_[static_cast<size_t>(a.seat)] && hasAll(hand, cs);
        case kPlay: return phase_ == kPlaying && a.seat == turn_ && hasAll(hand, cs) && beats(cs);
        case kPass: return phase_ == kPlaying && a.seat == turn_ && a.args.empty() && !last_.empty();
        }
        return false;
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        const auto& hand = hands_[static_cast<size_t>(seat)];
        if (phase_ == kExchange && owed_[static_cast<size_t>(seat)] > 0) {
            for (const auto& c : combos(hand, owed_[static_cast<size_t>(seat)])) v.push_back({kGive, seat, c});
            return v;
        }
        if (phase_ != kPlaying || seat != turn_) return v;
        for (const auto& g : groups(hand)) {
            for (int k = 1; k <= static_cast<int>(g.size()); ++k) {
                if (!last_.empty() && k != static_cast<int>(last_.size())) continue;
                for (const auto& c : combos(g, k)) {
                    std::vector<Card> cs(c.begin(), c.end());
                    if (beats(cs)) v.push_back({kPlay, seat, c});
                }
            }
        }
        if (!last_.empty()) v.push_back({kPass, seat, {}});
        return v;
    }

    std::vector<int> standings() const override {
        std::vector<int> order(static_cast<size_t>(seats()));
        for (int s = 0; s < seats(); ++s) order[static_cast<size_t>(s)] = s;
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
            const int pa = scores_[static_cast<size_t>(a)], pb = scores_[static_cast<size_t>(b)];
            if (pa != pb) return pa > pb;
            return place(a) < place(b);
        });
        return order;
    }

    std::string resultText() const override {
        const auto st = standings();
        const int w = st[0], top = scores_[static_cast<size_t>(w)];
        const std::string why = handsLimit() == 0 ? " (game to 11)" : handsLimit() > 1 ? " after " + lengthText() : "";
        if (st.size() > 1 && scores_[static_cast<size_t>(st[1])] == top)
            return seatName(w) + " wins on the last hand, tied on " + countOf(top, "point") + why + ".";
        return seatName(w) + " wins with " + countOf(top, "point") + why + "!";
    }

    std::string resultScore(int s) const override { return countOf(scores_[static_cast<size_t>(s)], "point"); }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int n = seats();
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to President. The aim is to get rid of all your cards before everyone else. The "
                     "first out becomes President and scores 2 points, the second Vice-President scores 1, and "
                     "the last one left is the Scum. " + (handsLimit() == 0 ? std::string("The first to 11 points wins.")
                                                          : handsLimit() == 1 ? std::string("This is a one-hand game.")
                                                                              : "The game lasts " + lengthText() + "."),
                     kPointNothing});
        t.push_back({"These are your cards, sorted from low to high. Suits don't matter, only ranks: 3 is the "
                     "lowest, then 4, 5 ... King, Ace" +
                         std::string(twosHigh() ? ", and 2 is the highest of all" : "; 2 is the lowest") +
                         (jokers() ? " (jokers beat everything)." : "."),
                     kZoneHand});
        t.push_back({"The other players sit around the table. You see how many cards they hold.",
                     kZoneOpponent + (viewer + 1) % n});
        t.push_back({"Cards played go here. The leader plays one card or a set of equal cards (a pair, three or "
                     "four of a kind). The next players must beat it with a HIGHER set of the SAME size - a pair "
                     "only beats a pair - or pass.",
                     kZoneTrick});
        t.push_back({"When everyone else passes, the cards are cleared and whoever played last leads again. "
                     "Passing is always allowed, and you can still play next time round.",
                     kZoneTrick});
        if (exchangeCount() > 0)
            t.push_back({"From the second hand on, the Scum must give their best card to the President, who gives "
                         "back any card they don't want.",
                         kPointNothing});
        t.push_back({"The points and last hand's ranks are here.", kPointSidebar});
        t.push_back({"Every move is written here, newest at the bottom.", kPointLog});
        t.push_back({"Click cards to choose them, then press Play; or press Pass. This line always says what to do "
                     "now.",
                     kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        if (phase_ == kExchange) {
            const int k = owed_[static_cast<size_t>(seat)];
            if (k <= 0) return "Waiting for the card exchange.";
            return "The exchange: you received " + std::string(k == 1 ? "the best card" : "the best cards") + " of " +
                   seatName(giveTo_[static_cast<size_t>(seat)]) + ". Now give back " +
                   (k == 1 ? "one card" : std::to_string(k) + " cards") +
                   " you don't want: your lowest single cards are best to give, since low cards are the hardest "
                   "to get rid of. Click " + (k == 1 ? "it" : "them") + ", then press Give.";
        }
        if (seat != turn_) return "Waiting for " + seatName(turn_) + ".";
        const auto& hand = hands_[static_cast<size_t>(seat)];
        if (last_.empty())
            return "You lead: play any single card, or a set of cards of the same rank (click them all, then "
                   "press Play). Leading your low cards early is good - high cards win later tricks and let you "
                   "lead again." +
                   std::string(groups(hand).size() == 1 ? " All your cards are one rank: play them all to go out!" : "");
        const int k = static_cast<int>(last_.size());
        std::string what = k == 1 ? "a single " : k == 2 ? "a pair of " : k == 3 ? "three " : "four ";
        std::string t = seatName(lastSeat_) + " played " +
                        (k == 1 ? "a single " + rankText(last_[0]) : what + pluralText(last_[0])) + ". To beat it you need " +
                        (k == 1 ? "one higher card" : std::to_string(k) + " cards of the same rank, higher than the " +
                                                         pluralText(last_[0])) +
                        ". ";
        bool any = false;
        for (const Action& a : legalActions(seat)) any = any || a.type == kPlay;
        if (!any) return t + "You can't beat it (the greyed cards can't help), so press Pass.";
        return t + "The bright cards can beat it: click them, then press Play. Or press Pass" +
               std::string(passOut() ? " (with this game's rules, passing keeps you out until someone leads again)."
                                     : " - you may still play next time round.") +
               " Keep your top cards for when you need to win a trick.";
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        if (phase_ == kExchange) return {kGive, seat, chooseGive(seat, level, rng)};
        if (phase_ != kPlaying) return {};
        if (level >= 3) return searchAction(seat, rng);
        return heuristicAction(seat, level);
    }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc;
        const int n = seats();
        const bool seated = viewer >= 0 && viewer < n;
        std::vector<int> counts(static_cast<size_t>(n));
        std::vector<std::string> line2(static_cast<size_t>(n));
        for (int s = 0; s < n; ++s) {
            const size_t k = hands_[static_cast<size_t>(s)].size();
            counts[static_cast<size_t>(s)] = static_cast<int>(k);
            // One short line on every plate, so no plate wraps taller than the
            // rest: the title once out (in the exchange, last hand's title),
            // else the cards held; the points; "passed".
            std::string l;
            const int pl = placeNow(s);
            if (pl >= 0) l = titleName(pl, n);
            else if (phase_ == kExchange && lastPlace(s) >= 0) l = titleName(lastPlace(s), n);
            else l = countOf(static_cast<long long>(k), "card");
            l += "  " + countOf(scores_[static_cast<size_t>(s)], "pt");
            if (phase_ == kPlaying && passed_[static_cast<size_t>(s)] && !last_.empty() && pl < 0) l += "  passed";
            line2[static_cast<size_t>(s)] = l;
        }
        addTable(sc, viewer, n, counts, line2, waitingOn());

        Zone trick;
        trick.id = kZoneTrick;
        trick.lay = Lay::Row;
        const int k = static_cast<int>(last_.size());
        trick.x = kScreenW / 2 - (k * kCardW + (k - 1) * 6) / 2;
        if (k == 0) trick.x = kScreenW / 2 - kCardW / 2;
        trick.y = 270;
        trick.showEmpty = true;
        for (Card c : last_) trick.cards.push_back(SceneCard{c, true, false, false, true});
        trick.label = k ? seatName(lastSeat_) + " played" : "New trick";
        sc.zones.push_back(trick);

        std::vector<Card> shown;
        const bool myTurn = seated && phase_ == kPlaying && viewer == turn_;
        if (seated) {
            shown = sortedByPower(hands_[static_cast<size_t>(viewer)]);
            std::function<bool(Card)> ok;
            if (myTurn) {
                std::vector<Card> useful;
                for (const Action& a : legalActions(viewer))
                    if (a.type == kPlay)
                        for (int c : a.args) useful.push_back(c);
                ok = [useful](Card c) { return hasCard(useful, c); };
            }
            sc.zones.push_back(handZone(shown, ok, sel));
        }

        if (phase_ == kExchange) {
            const int owe = seated ? owed_[static_cast<size_t>(viewer)] : 0;
            if (owe > 0) {
                const int to = giveTo_[static_cast<size_t>(viewer)];
                sc.prompt = "Choose " + std::string(owe == 1 ? "a card" : std::to_string(owe) + " cards") + " to give back to " +
                            seatName(to) + ".";
                const auto chosen = selectedCards(sel, kZoneHand, shown);
                sc.buttons.push_back({kBtnGive, "Give to " + seatName(to), static_cast<int>(chosen.size()) == owe});
            } else {
                sc.prompt = "Waiting for the card exchange.";
            }
        } else if (phase_ == kPlaying) {
            if (myTurn) {
                if (last_.empty()) sc.prompt = "Your lead: play any card, or a set of equal cards.";
                else
                    sc.prompt = "Beat " + describe(last_) + " with " + std::to_string(last_.size()) +
                                (last_.size() == 1 ? " higher card" : " higher equal cards") + ", or pass.";
                const auto chosen = selectedCards(sel, kZoneHand, shown);
                sc.buttons.push_back({kBtnPlay, "Play", !chosen.empty() && beats(chosen)});
                sc.buttons.push_back({kBtnPass, "Pass", !last_.empty()});
            } else {
                sc.prompt = "Waiting for " + seatName(turn_) + ".";
            }
        } else {
            sc.prompt = resultText();
        }

        // Short: with seven players a seat sits next to the sidebar. The
        // points are on the name plates.
        sc.sidebar.push_back("Hand " + std::to_string(handNo_) + "   (" + lengthText() + ")");
        sc.sidebar.push_back(std::string("Twos ") + (twosHigh() ? "high" : "low") + (jokers() ? ", jokers top" : ""));
        if (passOut()) sc.sidebar.push_back("A pass: out until a new lead");
        // The titles from the last hand (the plates show them only in the
        // exchange): who leads, and who gives their best cards.
        if (!titles_.empty())
            sc.sidebar.push_back("President " + seatName(titles_.front()) + ", Scum " + seatName(titles_.back()));
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer < 0 || viewer >= seats()) return r;
        const auto shown = sortedByPower(hands_[static_cast<size_t>(viewer)]);
        auto act = [&](const Action& a) {
            if (isLegal(a)) {
                r.act = true;
                r.action = a;
                sel.clear();
            }
        };
        if (p.kind == Pick::ButtonPick) {
            const auto chosen = selectedCards(sel, kZoneHand, shown);
            if (p.button == kBtnPlay) act({kPlay, viewer, std::vector<int>(chosen.begin(), chosen.end())});
            else if (p.button == kBtnPass) act({kPass, viewer, {}});
            else if (p.button == kBtnGive) act({kGive, viewer, std::vector<int>(chosen.begin(), chosen.end())});
            return r;
        }
        if (p.kind != Pick::CardPick || p.zone != kZoneHand || p.index < 0 || p.index >= static_cast<int>(shown.size()))
            return r;
        if (phase_ == kExchange && owed_[static_cast<size_t>(viewer)] > 0) {
            toggle(sel, p, static_cast<size_t>(owed_[static_cast<size_t>(viewer)]));
        } else if (phase_ == kPlaying && viewer == turn_) {
            // A card of another rank starts a new choice.
            const Card c = shown[static_cast<size_t>(p.index)];
            const auto chosen = selectedCards(sel, kZoneHand, shown);
            if (!chosen.empty() && power(chosen[0]) != power(c)) sel.clear();
            toggle(sel, p, 4);
        }
        return r;
    }

protected:
    void doApply(const Action& a) override {
        const int n = seats();
        auto& hand = hands_[static_cast<size_t>(a.seat)];
        std::vector<Card> cs(a.args.begin(), a.args.end());
        switch (a.type) {
        case kGive: {
            removeCards(hand, cs);
            const int to = giveTo_[static_cast<size_t>(a.seat)];
            for (Card c : cs) hands_[static_cast<size_t>(to)].push_back(c);
            sent_[static_cast<size_t>(a.seat)] = cs;
            owed_[static_cast<size_t>(a.seat)] = 0;
            note(seatName(a.seat) + " gives " + std::to_string(cs.size()) + (cs.size() == 1 ? " card" : " cards") + " to " +
                 seatName(to) + ".");
            note("You gave " + listCards(cs) + " to " + seatName(to) + ".", a.seat);
            note(seatName(a.seat) + " gave you " + listCards(cs) + ".", to);
            bool done = true;
            for (int o : owed_) done = done && o == 0;
            if (done) {
                phase_ = kPlaying;
                turn_ = leader_;
            }
            return;
        }
        case kPlay: {
            removeCards(hand, cs);
            last_ = cs;
            lastSeat_ = a.seat;
            passCount_ = 0;
            if (!passOut()) std::fill(passed_.begin(), passed_.end(), false);
            note(seatName(a.seat) + " plays " + describe(cs) + ".");
            if (hand.empty()) {
                order_.push_back(a.seat);
                note(seatName(a.seat) + " is out: " + titleName(static_cast<int>(order_.size()) - 1, n) + "!");
                if (holding() == 1) {
                    for (int s = 0; s < n; ++s)
                        if (!hands_[static_cast<size_t>(s)].empty()) order_.push_back(s);
                    endHand();
                    return;
                }
            }
            turn_ = nextActive(a.seat);
            return;
        }
        case kPass: {
            note(seatName(a.seat) + " passes.");
            passed_[static_cast<size_t>(a.seat)] = true;
            ++passCount_;
            const bool lastIn = !hands_[static_cast<size_t>(lastSeat_)].empty();
            bool cleared = passCount_ >= holding() - (lastIn ? 1 : 0);
            if (passOut()) { // everyone else still holding cards has passed in this trick
                cleared = true;
                for (int s = 0; s < n; ++s)
                    if (s != lastSeat_ && !hands_[static_cast<size_t>(s)].empty() && !passed_[static_cast<size_t>(s)])
                        cleared = false;
            }
            if (cleared) {
                // Everyone else passed: the trick is cleared.
                const int lead = lastIn ? lastSeat_ : nextHolding(lastSeat_);
                last_.clear();
                std::fill(passed_.begin(), passed_.end(), false);
                passCount_ = 0;
                note(seatName(lead) + " leads.");
                turn_ = lead;
                lastSeat_ = lead;
                return;
            }
            turn_ = nextActive(a.seat);
            return;
        }
        }
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // Other hands are unknown, except the cards this seat gave in the
        // exchange while the receiver still holds them.
        const auto& known = sent_[static_cast<size_t>(seat)];
        const int to = giveTo_[static_cast<size_t>(seat)];
        std::vector<Card*> slots;
        for (int s = 0; s < seats(); ++s) {
            if (s == seat) continue;
            std::vector<Card> keep = s == to ? known : std::vector<Card>{};
            for (Card& c : hands_[static_cast<size_t>(s)]) {
                auto it = std::find(keep.begin(), keep.end(), c);
                if (it != keep.end()) {
                    keep.erase(it);
                    continue;
                }
                slots.push_back(&c);
            }
        }
        shuffleSlots(slots, rng);
    }

private:
    std::vector<std::vector<Card>> hands_, sent_;
    std::vector<int> scores_, titles_, order_, owed_, giveTo_;
    std::vector<bool> passed_;
    std::vector<Card> last_;
    Phase phase_ = kPlaying;
    int handNo_ = 0, turn_ = 0, leader_ = 0, lastSeat_ = 0, passCount_ = 0;
    bool quiet_ = false;

    bool twosHigh() const { return setup_.opt(kOptTwos) == 0; }
    bool jokers() const { return setup_.opt(kOptJokers) == 1; }
    int exchangeCount() const {
        const int e = setup_.opt(kOptExchange);
        return e == 0 ? 1 : e == 1 ? 2 : 0;
    }
    bool passOut() const { return setup_.opt(kOptPassing) == 1; }
public:
    // Out of cards in the last hand of a game of so many hands.
    bool seatOut(int s) const override {
        return handsLimit() > 0 && handNo_ >= handsLimit() && std::find(order_.begin(), order_.end(), s) != order_.end();
    }

private:
    int handsLimit() const {
        static const int v[] = {0, 5, 10, 1};
        return v[std::clamp(setup_.opt(kOptLength), 0, 3)];
    }
    std::string lengthText() const {
        const int h = handsLimit();
        if (h == 0) return "game to 11 points";
        return h == 1 ? "a one-hand game" : std::to_string(h) + " hands";
    }

    void note(const std::string& t, int seat = -1) {
        if (!quiet_) say(t, seat);
    }

    // Strength of a card: 3 lowest; 2 above the Ace unless twos are low; jokers top.
    int power(Card c) const {
        if (isJoker(c)) return 16;
        const int r = rankOf(c);
        if (r == 2) return twosHigh() ? 15 : 2;
        return r;
    }
    std::string rankText(Card c) const { return isJoker(c) ? "Joker" : shedding::rankWord(rankOf(c)); }
    std::string pluralText(Card c) const { return isJoker(c) ? "Jokers" : shedding::rankPlural(rankOf(c)); }
    std::string describe(const std::vector<Card>& cs) const {
        if (cs.empty()) return "nothing";
        if (cs.size() == 1) return "the " + cardName(cs[0]);
        return shedding::countOf(static_cast<int>(cs.size()), isJoker(cs[0]) ? 15 : rankOf(cs[0]));
    }

    std::vector<Card> sortedByPower(const std::vector<Card>& h) const {
        std::vector<Card> v = h;
        std::stable_sort(v.begin(), v.end(), [&](Card a, Card b) {
            if (power(a) != power(b)) return power(a) < power(b);
            return a < b;
        });
        return v;
    }

    // Cards grouped by equal power, lowest group first.
    std::vector<std::vector<Card>> groups(const std::vector<Card>& hand) const {
        std::vector<std::vector<Card>> g;
        for (Card c : sortedByPower(hand)) {
            if (g.empty() || power(g.back()[0]) != power(c)) g.push_back({});
            g.back().push_back(c);
        }
        return g;
    }

    // Every way to choose k of the cards (duplicates of equal jokers removed).
    static std::vector<std::vector<int>> combos(const std::vector<Card>& cards, int k) {
        std::vector<std::vector<int>> out;
        const int m = static_cast<int>(cards.size());
        if (k <= 0 || k > m) return out;
        std::vector<int> idx(static_cast<size_t>(k));
        for (int i = 0; i < k; ++i) idx[static_cast<size_t>(i)] = i;
        while (true) {
            std::vector<int> c;
            for (int i : idx) c.push_back(cards[static_cast<size_t>(i)]);
            std::vector<int> key = c;
            std::sort(key.begin(), key.end());
            bool dup = false;
            for (const auto& o : out) {
                std::vector<int> ok = o;
                std::sort(ok.begin(), ok.end());
                dup = dup || ok == key;
            }
            if (!dup) out.push_back(c);
            int i = k - 1;
            while (i >= 0 && idx[static_cast<size_t>(i)] == m - k + i) --i;
            if (i < 0) break;
            ++idx[static_cast<size_t>(i)];
            for (int j = i + 1; j < k; ++j) idx[static_cast<size_t>(j)] = idx[static_cast<size_t>(j - 1)] + 1;
        }
        return out;
    }

    // Is this a set of equal cards that may be played now?
    bool beats(const std::vector<Card>& cs) const {
        if (cs.empty() || cs.size() > 4) return false;
        for (Card c : cs)
            if (c < 0 || c > kJoker || power(c) != power(cs[0])) return false;
        if (last_.empty()) return true;
        return cs.size() == last_.size() && power(cs[0]) > power(last_[0]);
    }

    int holding() const {
        int k = 0;
        for (const auto& h : hands_) k += !h.empty();
        return k;
    }
    int nextHolding(int s) const {
        const int n = seats();
        for (int i = 1; i <= n; ++i) {
            const int t = (s + i) % n;
            if (!hands_[static_cast<size_t>(t)].empty()) return t;
        }
        return s;
    }
    // The next seat that may act in this trick.
    int nextActive(int s) const {
        const int n = seats();
        for (int i = 1; i <= n; ++i) {
            const int t = (s + i) % n;
            if (hands_[static_cast<size_t>(t)].empty()) continue;
            if (passOut() && passed_[static_cast<size_t>(t)]) continue;
            return t;
        }
        return s;
    }

    // Finishing place this hand (0 = President), or -1 if still playing.
    int placeNow(int s) const {
        for (size_t i = 0; i < order_.size(); ++i)
            if (order_[i] == s) return static_cast<int>(i);
        return -1;
    }
    int lastPlace(int s) const {
        for (size_t i = 0; i < titles_.size(); ++i)
            if (titles_[i] == s) return static_cast<int>(i);
        return -1;
    }
    // For ties: this hand's place if finished, else last hand's.
    int place(int s) const {
        const int p = lastPlace(s);
        return p >= 0 ? p : s;
    }
    static std::string titleName(int place, int n) {
        if (place < 0) return "";
        if (place == 0) return "President";
        if (place == n - 1) return "Scum";
        if (place == 1) return "Vice-President";
        if (place == n - 2 && n >= 4) return "Vice-Scum";
        return "Citizen";
    }
    static int points(int place) { return place == 0 ? 2 : place == 1 ? 1 : 0; }

    void resetHandState() {
        const int n = seats();
        order_.clear();
        last_.clear();
        passed_.assign(static_cast<size_t>(n), false);
        passCount_ = 0;
        owed_.assign(static_cast<size_t>(n), 0);
        giveTo_.assign(static_cast<size_t>(n), -1);
        sent_.assign(static_cast<size_t>(n), {});
    }

    void startHand() {
        const int n = seats();
        ++handNo_;
        resetHandState();
        const int dealer = titles_.empty() ? n - 1 : titles_.back();
        std::vector<Card> deck = makeDeck(1, jokers() ? 2 : 0);
        rng_.shuffle(deck);
        hands_.assign(static_cast<size_t>(n), {});
        for (size_t i = 0; i < deck.size(); ++i) hands_[static_cast<size_t>((dealer + 1 + static_cast<int>(i)) % n)].push_back(deck[i]);
        leader_ = titles_.empty() ? (dealer + 1) % n : titles_[0];
        lastSeat_ = turn_ = leader_;
        note("Hand " + std::to_string(handNo_) + ": " + seatName(dealer) + " deals.");
        phase_ = kPlaying;
        const int k = exchangeCount();
        if (titles_.empty() || k == 0) return;
        auto exchange = [&](int giver, int taker, int count) {
            auto& gh = hands_[static_cast<size_t>(giver)];
            std::vector<Card> best = sortedByPower(gh);
            best.erase(best.begin(), best.end() - count);
            removeCards(gh, best);
            for (Card c : best) hands_[static_cast<size_t>(taker)].push_back(c);
            sent_[static_cast<size_t>(giver)] = best;
            giveTo_[static_cast<size_t>(giver)] = taker;
            giveTo_[static_cast<size_t>(taker)] = giver;
            owed_[static_cast<size_t>(taker)] = count;
            note(seatName(giver) + " (" + titleName(lastPlace(giver), n) + ") gives their best " +
                 (count == 1 ? std::string("card") : std::to_string(count) + " cards") + " to " + seatName(taker) + ".");
            note("You gave " + listCards(best) + " to " + seatName(taker) + ".", giver);
            note(seatName(giver) + " gave you " + listCards(best) + ".", taker);
        };
        exchange(titles_.back(), titles_[0], k);
        if (k == 2 && n >= 4) exchange(titles_[static_cast<size_t>(n - 2)], titles_[1], 1);
        phase_ = kExchange;
    }

    void endHand() {
        const int n = seats();
        titles_ = order_;
        std::ostringstream sum;
        sum << "End of hand " << handNo_ << "\n\n";
        for (int i = 0; i < n; ++i) {
            const int s = order_[static_cast<size_t>(i)];
            scores_[static_cast<size_t>(s)] += points(i);
            sum << i + 1 << ". " << seatName(s) << " - " << titleName(i, n) << ":  +" << points(i) << "   total "
                << scores_[static_cast<size_t>(s)] << "\n";
        }
        bool over;
        if (handsLimit() > 0) {
            over = handNo_ >= handsLimit();
        } else {
            const int top = *std::max_element(scores_.begin(), scores_.end());
            const int tops = static_cast<int>(std::count(scores_.begin(), scores_.end(), top));
            over = top >= 11 && tops == 1;
            if (top >= 11 && !over) sum << "\nThe top score is tied: one more hand.";
        }
        if (over) {
            phase_ = kOver;
            sum << "\n" << resultText();
            note(resultText());
            if (!quiet_) pause(sum.str());
            return;
        }
        if (!quiet_) pause(sum.str());
        startHand();
    }

    // ---- Computer players -----------------------------------------------------

    std::vector<int> chooseGive(int seat, int level, tabletop::Rng& rng) const {
        const int k = owed_[static_cast<size_t>(seat)];
        auto hand = hands_[static_cast<size_t>(seat)];
        if (level <= 1) {
            std::vector<Card> h = hand;
            std::vector<int> out;
            for (int i = 0; i < k; ++i) {
                const int j = rng.below(static_cast<int>(h.size()));
                out.push_back(h[static_cast<size_t>(j)]);
                h.erase(h.begin() + j);
            }
            return out;
        }
        const auto gs = groups(hand);
        // Lowest first; a card that is part of a set counts a little higher.
        std::vector<std::pair<int, Card>> scored;
        for (const auto& g : gs)
            for (Card c : g) scored.push_back({power(c) * 10 + (g.size() > 1 ? 35 : 0), c});
        std::stable_sort(scored.begin(), scored.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        std::vector<int> out;
        for (int i = 0; i < k; ++i) out.push_back(scored[static_cast<size_t>(i)].second);
        return out;
    }

    Action heuristicAction(int seat, int level) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        const auto gs = groups(hand);
        if (last_.empty()) {
            if (level <= 1) return {kPlay, seat, {gs[0][0]}};
            if (gs.size() == 1) return {kPlay, seat, std::vector<int>(gs[0].begin(), gs[0].end())};
            // Two groups, one of them unbeatable-ish: play the high one first.
            if (gs.size() == 2 && power(gs[1][0]) >= 15) return {kPlay, seat, std::vector<int>(gs[1].begin(), gs[1].end())};
            return {kPlay, seat, std::vector<int>(gs[0].begin(), gs[0].end())};
        }
        const int need = static_cast<int>(last_.size());
        const int lp = power(last_[0]);
        const std::vector<Card>* best = nullptr;
        int bestScore = 1 << 30;
        for (const auto& g : gs) {
            if (static_cast<int>(g.size()) < need || power(g[0]) <= lp) continue;
            int sc = power(g[0]) * 10;
            if (level >= 2) {
                if (static_cast<int>(g.size()) > need) sc += 60; // breaking a set
                if (power(g[0]) >= 15 && hand.size() > 5) sc += 200; // keep the top cards
            }
            if (sc < bestScore) best = &g, bestScore = sc;
        }
        if (!best) return {kPass, seat, {}};
        if (level >= 2 && bestScore >= 200 && hand.size() > 5 && static_cast<int>(best->size()) >= need) {
            // Only top cards would do: pass unless someone is about to go out.
            bool danger = false;
            for (int s = 0; s < seats(); ++s)
                if (s != seat && !hands_[static_cast<size_t>(s)].empty() && hands_[static_cast<size_t>(s)].size() <= 2) danger = true;
            if (!danger) return {kPass, seat, {}};
        }
        return {kPlay, seat, std::vector<int>(best->begin(), best->begin() + need)};
    }

    void step(const Action& a) {
        if (isLegal(a)) doApply(a);
    }

    // The Expert: each kind of play (rank and size) tried against many guesses
    // of the hidden hands, the rest of the hand played out by Normal players.
    Action searchAction(int seat, tabletop::Rng& rng) const {
        std::vector<Action> cands;
        for (const Action& a : legalActions(seat)) {
            bool same = false;
            for (const Action& c : cands)
                same = same || (c.type == a.type && c.args.size() == a.args.size() &&
                                (a.args.empty() || power(c.args[0]) == power(a.args[0])));
            if (!same) cands.push_back(a);
        }
        if (cands.size() == 1) return cands[0];
        President base(*this);
        base.log_.clear();
        base.history_.clear();
        base.quiet_ = true;
        const int n = seats();
        // The same guesses of the hidden hands for every choice, so the
        // choices are compared fairly with few trials.
        const int sims = std::max(8, 120 / static_cast<int>(cands.size()));
        std::vector<President> deals;
        for (int k = 0; k < sims; ++k) {
            deals.push_back(base);
            deals.back().hideFrom(seat, rng);
        }
        Action best = cands[0];
        long long bestValue = -(1LL << 60);
        for (const Action& a : cands) {
            long long total = 0;
            for (const President& deal : deals) {
                President sim(deal);
                sim.step(a);
                const int hand = sim.handNo_;
                int guard = 0;
                while (sim.phase_ == kPlaying && sim.handNo_ == hand && ++guard < 400) {
                    const int who = sim.turn_;
                    sim.step(sim.heuristicAction(who, 2));
                }
                // Value of the finishing place: (n - place)^2, so being
                // President counts most.
                int pl = -1;
                const auto& ord = sim.handNo_ != hand || sim.phase_ == kOver ? sim.titles_ : sim.order_;
                for (size_t i = 0; i < ord.size(); ++i)
                    if (ord[i] == seat) pl = static_cast<int>(i);
                if (pl < 0) pl = n - 1;
                total += (n - pl) * (n - pl);
            }
            if (total > bestValue) best = a, bestValue = total;
        }
        return best;
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<President>(s); }

} // namespace

namespace shedding {
std::unique_ptr<Match> presidentAt(const Setup& s, const Position& p) { return std::make_unique<President>(s, p); }
} // namespace shedding

const GameInfo& presidentInfo() {
    static const GameInfo info{
        "president",
        "President",
        "Shedding",
        "Climb the ranks by shedding your cards first.",
        3,
        7,
        4,
        false,
        {
            {"twos", "Twos", "Where the twos rank.", {"High (above Aces)", "Low (Aces high)"}, 0},
            {"jokers", "Jokers", "Add two jokers, ranking above every other card.", {"None", "Two jokers, highest"}, 0},
            {"exchange", "Card exchange", "Cards swapped before each hand after the first.",
             {"Scum's best card for any card", "Two cards, and one between the Vices", "No exchange"}, 0},
            {"passing", "Passing", "Whether a player who passes may play again in the same trick.",
             {"May play again after passing", "Out until the next lead"}, 0},
            {"length", "Game length", "When the game ends; the most points wins.",
             {"First to 11 points", "5 hands", "10 hands", "1 hand"}, 0},
        },
        &create,
        1,
    };
    return info;
}

} // namespace ct
