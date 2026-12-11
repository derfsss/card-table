// Spades (docs/rules/spades.md): two partnerships bid tricks; spades are
// always trumps. Nil, blind nil and bags as options.
#include <algorithm>
#include <sstream>

#include "cards/table.hpp"
#include "families/tricks/rig.hpp"
#include "families/tricks/trickmatch.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using tricks::Play;

enum Opt { kOptTarget, kOptNil, kOptBlind, kOptBags, kOptBreaking, kOptLosing };
enum ActType { kBid = 0, kBlind = 1, kExchange = 2, kPlay = 3 };
enum Phase { kBidding, kExchanging, kPlaying, kOver };
enum ButtonId { kBtnBlind = 1, kBtnLook = 2, kBtnPass = 3, kBtnBid = 100 };

const tricks::TrickRules kRules{kSpades};

class Spades : public tricks::TrickMatch {
public:
    explicit Spades(const Setup& s) : TrickMatch(s) {
        dealer_ = rng_.below(4);
        startHand();
    }

    Spades(const Setup& s, const tricks::Rig& r) : TrickMatch(s) {
        dealer_ = (r.dealer + 3) % 4;
        if (r.scores.size() >= 2) scores_[0] = r.scores[0], scores_[1] = r.scores[1];
        if (r.bags.size() >= 2) bags_[0] = r.bags[0], bags_[1] = r.bags[1];
        startHand();
        hands_ = r.hands;
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Spades>(*this); }
    std::vector<int> scoreList() const { return {scores_[0], scores_[1], bags_[0], bags_[1]}; }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        switch (phase_) {
        case kBidding:
        case kPlaying: return {turn_};
        case kExchanging: return {exchanges_.front().first};
        case kOver: break;
        }
        return {};
    }

    bool isLegal(const Action& a) const override {
        if (a.seat < 0 || a.seat > 3) return false;
        const auto& hand = hands_[static_cast<size_t>(a.seat)];
        switch (a.type) {
        case kBlind:
            return phase_ == kBidding && a.seat == turn_ && !looked_[a.seat] && a.args.size() == 1 &&
                   (a.args[0] == 0 || (a.args[0] == 1 && blindAllowed(a.seat)));
        case kBid:
            return phase_ == kBidding && a.seat == turn_ && looked_[a.seat] && a.args.size() == 1 &&
                   a.args[0] >= (nilOn() ? 0 : 1) && a.args[0] <= 13;
        case kExchange: {
            if (phase_ != kExchanging || a.seat != exchanges_.front().first || a.args.size() != 2) return false;
            if (a.args[0] == a.args[1]) return false;
            return hasAll(hand, {a.args[0], a.args[1]});
        }
        case kPlay:
            return phase_ == kPlaying && a.seat == turn_ && a.args.size() == 1 && hasCard(legalPlays(a.seat), a.args[0]);
        }
        return false;
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (seat < 0 || seat > 3 || waitingOn().empty() || waitingOn()[0] != seat) return v;
        switch (phase_) {
        case kBidding:
            if (!looked_[seat]) {
                v.push_back({kBlind, seat, {0}});
                if (blindAllowed(seat)) v.push_back({kBlind, seat, {1}});
            } else {
                for (int b = nilOn() ? 0 : 1; b <= 13; ++b) v.push_back({kBid, seat, {b}});
            }
            break;
        case kExchanging: {
            const auto& h = hands_[static_cast<size_t>(seat)];
            for (size_t i = 0; i < h.size(); ++i)
                for (size_t j = i + 1; j < h.size(); ++j) v.push_back({kExchange, seat, {h[i], h[j]}});
            break;
        }
        case kPlaying:
            for (Card c : legalPlays(seat)) v.push_back({kPlay, seat, {c}});
            break;
        case kOver: break;
        }
        return v;
    }

    std::vector<int> standings() const override {
        const int w = winningTeam();
        return {w, w + 2, 1 - w, 3 - w};
    }

    std::vector<int> winners() const override {
        const int w = winningTeam();
        return {w, w + 2};
    }

    std::string resultText() const override {
        const int w = winningTeam();
        std::string t = tricks::pairName(*this, w, w + 2) + " win " + std::to_string(scores_[w]) + " to " +
                        std::to_string(scores_[1 - w]);
        // Why the game ended, when it wasn't the target: the losers fell to the losing score.
        const int low = losingScore();
        if (low < 0 && scores_[1 - w] <= low && scores_[w] < target())
            return t + ": " + tricks::pairName(*this, 1 - w, 3 - w) + " fell to " + std::to_string(low) + ".";
        return t + "!";
    }

    std::vector<ResultLine> resultLines() const override {
        const int w = winningTeam();
        return resultSides({{{w, w + 2}, countOf(scores_[w], "point")}, {{1 - w, 3 - w}, countOf(scores_[1 - w], "point")}});
    }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int v = std::max(0, viewer), partner = (v + 2) % 4;
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Spades. You and " + seatName(partner) + " (opposite you) are partners against " +
                         tricks::pairName(*this, (v + 1) % 4, (v + 3) % 4) +
                         ". Before each hand, everyone bids how many of the 13 tricks they expect to win. Your side "
                         "must win at least the total of your two bids. The first side to " +
                         std::to_string(target()) + " points wins.",
                     kPointNothing});
        t.push_back({"These are your 13 cards. Spades are always trumps: any spade beats any card of another suit.",
                     kZoneHand});
        t.push_back({"This is your partner, " + seatName(partner) + ". Your bids are added together, and so are your "
                     "tricks.",
                     kZoneOpponent + partner});
        t.push_back({"Your opponents sit on either side of you.", kZoneOpponent + (v + 1) % 4});
        t.push_back({"Scoring: make your side's bid and you score 10 points per trick bid, plus 1 for each extra "
                     "trick (a 'bag'). Fall short and you lose 10 per trick bid." +
                         std::string(bagsOn() ? " Every 10 bags cost 100 points, so don't bid too low either." : "") +
                         (nilOn() ? " A bid of Nil means you promise to win no tricks at all: 100 points if you "
                                    "manage it, minus 100 if you don't."
                                  : ""),
                     kPointNothing});
        t.push_back({"Bids, tricks won and the scores are shown here and on the name plates.", kPointSidebar});
        t.push_back({"Every bid and trick is written here, newest at the bottom.", kPointLog});
        t.push_back({"This line says what to do now. When it is your turn to bid, buttons with the bids appear "
                     "above your cards. Rules shows the full rules at any time.",
                     kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        const int team = seat % 2, partner = (seat + 2) % 4;
        switch (phase_) {
        case kOver: return resultText();
        case kBidding: {
            if (seat != turn_) return "Waiting for " + seatName(turn_) + " to bid.";
            if (!looked_[seat]) {
                if (!blindAllowed(seat))
                    return "Your partner bid Blind Nil, so you may not: press Look at my cards, then bid.";
                return std::string(setup_.opt(kOptBlind) == 2 ? "In this game, " : "Your side is behind by 100 or more, so ") +
                       "before looking at your cards you may bid Blind Nil: "
                       "you promise to win no tricks without seeing your hand (200 points if you do, minus 200 if "
                       "you don't). You and your partner then swap two cards. It is a gamble for a side that is far "
                       "behind; usually just look at your cards.";
            }
            std::string t = "Bid how many tricks you expect to win. ";
            const int pb = bids_[partner];
            if (pb >= 0)
                t += seatName(partner) + " bid " + bidText(partner) + "; your bids are added together. ";
            t += "Count your sure tricks: Aces, Kings with another card of their suit, high spades, and with "
                 "spades to spare, suits you have none or one of (you can trump them). ";
            if (nilOn()) t += "With no high cards and few, low spades, Nil (no tricks at all) is worth 100. ";
            return t + "Rule of thumb: when unsure, bid a little low - an extra trick costs a point, a missed bid "
                       "costs ten per trick.";
        }
        case kExchanging: {
            const auto& e = exchanges_.front();
            if (seat != e.first) return "Waiting for " + seatName(e.first) + " to pass two cards.";
            if (blind_[seat])
                return "You bid Blind Nil, so you now pass two cards to your partner, " + seatName(e.second) +
                       ", who gives you two back. Pass your highest cards (high spades first): they are the ones "
                       "that would win tricks. Click two cards, then press Pass 2 cards.";
            return "Your partner bid Blind Nil and passed you two cards. Pass two back: your lowest cards, so they "
                   "cannot win tricks. Click two cards, then press Pass 2 cards.";
        }
        case kPlaying: break;
        }
        if (seat != turn_) return "Waiting for " + seatName(turn_) + " to play.";
        const int need = teamBid(team) - contractTricks(team);
        std::string t;
        int want = +1;
        if (isNil(seat)) {
            t = "You bid " + std::string(blind_[seat] ? "Blind Nil" : "Nil") +
                ": try not to win any trick - play under the winning card whenever you can. ";
            want = -1;
        } else if (need > 0) {
            t = "Your side bid " + std::to_string(teamBid(team)) + " and has " + std::to_string(contractTricks(team)) +
                ": " + std::to_string(need) + " more to make it. ";
        } else {
            t = "Your side has made its bid. Extra tricks are bags" +
                std::string(bagsOn() ? " (ten of them cost 100 points)" : "") +
                ", but stopping the other side making theirs is worth more. ";
        }
        if (isNil(partner) && won_[partner] == 0)
            t += "Your partner bid Nil: help by winning tricks your partner would otherwise take. ";
        if (trick_.empty() && !broken_ && !breakAnyTime()) {
            bool only = true;
            for (Card c : hands_[static_cast<size_t>(seat)]) only = only && suitOf(c) == kSpades;
            t += only ? "You have only spades, so you may lead one. "
                      : "Spades are not broken yet (nobody has trumped with one), so you may not lead a spade. ";
        }
        return t + playHelp(seat, legalPlays(seat), kRules, isNil(partner) ? -1 : partner, want);
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        switch (phase_) {
        case kBidding:
            if (!looked_[seat]) return {kBlind, seat, {chooseBlind(seat, level) ? 1 : 0}};
            if (level >= 3) {
                const int b = heuristicBid(seat, 2);
                std::vector<Action> cands;
                for (int x : {b - 1, b, b + 1})
                    if (x >= 1 && x <= 13) cands.push_back({kBid, seat, {x}});
                if (nilOn() && b <= 2 && !isNil((seat + 2) % 4)) cands.push_back({kBid, seat, {0}});
                return searchBest(seat, cands, 24, rng);
            }
            return {kBid, seat, {heuristicBid(seat, level)}};
        case kExchanging: return {kExchange, seat, chooseExchange(seat)};
        case kPlaying: {
            const auto legal = legalPlays(seat);
            if (level >= 3 && legal.size() > 1) {
                std::vector<Action> cands;
                for (Card c : legal) cands.push_back({kPlay, seat, {c}});
                return searchBest(seat, cands, std::max(10, 160 / static_cast<int>(legal.size())), rng);
            }
            return {kPlay, seat, {heuristicPlay(seat, level, rng)}};
        }
        case kOver: break;
        }
        return {};
    }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc;
        const bool seated = viewer >= 0 && viewer < 4;
        std::vector<int> counts(4);
        std::vector<std::string> line2(4);
        for (int s = 0; s < 4; ++s) {
            counts[static_cast<size_t>(s)] = static_cast<int>(hands_[static_cast<size_t>(s)].size());
            std::string l;
            if (bids_[s] < 0) l += phase_ == kBidding ? "no bid yet" : "";
            else l += "bid " + bidText(s) + ", won " + std::to_string(won_[s]);
            if (s == dealer_) l += "  (dealer)";
            line2[static_cast<size_t>(s)] = l;
        }
        addTable(sc, viewer, 4, counts, line2, waitingOn());
        if (!trick_.empty()) addCentre(sc, viewer, 4, trick_, -1);
        else if (!lastTrick_.empty()) addCentre(sc, viewer, 4, lastTrick_, lastWinner_);

        const bool myTurn = seated && !waitingOn().empty() && waitingOn()[0] == viewer;
        if (seated) {
            if (!looked_[viewer]) {
                Zone z = handZone(std::vector<Card>(hands_[static_cast<size_t>(viewer)].size(), kNoCard), nullptr, {});
                for (SceneCard& c : z.cards) c.up = false;
                sc.zones.push_back(z);
            } else {
                const auto shown = sortedHand(hands_[static_cast<size_t>(viewer)]);
                std::function<bool(Card)> playable;
                if (phase_ == kPlaying && viewer == turn_) {
                    const auto legal = legalPlays(viewer);
                    playable = [legal](Card c) { return hasCard(legal, c); };
                }
                sc.zones.push_back(handZone(shown, playable, myTurn && phase_ == kExchanging ? sel : std::vector<Pick>{}));
            }
        }

        switch (phase_) {
        case kBidding:
            if (myTurn && !looked_[viewer]) {
                sc.prompt = "Blind nil, or look at your cards?";
                if (blindAllowed(viewer)) sc.buttons.push_back({kBtnBlind, "Blind nil"});
                sc.buttons.push_back({kBtnLook, "Look at my cards"});
            } else if (myTurn) {
                sc.prompt = "Your bid: how many tricks will you win?";
                if (nilOn()) sc.buttons.push_back({kBtnBid, "Nil"});
                for (int b = 1; b <= 13; ++b) sc.buttons.push_back({kBtnBid + b, std::to_string(b)});
            } else {
                sc.prompt = "Waiting for " + seatName(turn_) + " to bid.";
            }
            break;
        case kExchanging: {
            const auto& e = exchanges_.front();
            if (myTurn) {
                sc.prompt = "Choose two cards to pass to " + seatName(e.second) + ".";
                sc.buttons.push_back({kBtnPass, "Pass 2 cards", sel.size() == 2});
            } else {
                sc.prompt = seatName(e.first) + " is choosing two cards to pass to " + seatName(e.second) + ".";
            }
            break;
        }
        case kPlaying:
            if (myTurn) {
                if (trick_.empty()) sc.prompt = broken_ || breakAnyTime() ? "Your lead." : "Your lead (spades are not broken yet).";
                else sc.prompt = "Your turn: follow suit if you can.";
            } else {
                sc.prompt = "Waiting for " + seatName(turn_) + ".";
            }
            break;
        case kOver: sc.prompt = resultText(); break;
        }

        sc.sidebar.push_back("Hand " + std::to_string(handNo_) + "   game to " + std::to_string(target()));
        sc.sidebar.push_back("Dealer: " + seatName(dealer_));
        sc.sidebar.push_back(broken_ ? "Spades are broken" : "Spades not broken");
        sc.sidebar.push_back("");
        for (int t = 0; t < 2; ++t) {
            sc.sidebar.push_back(tricks::pairName(*this, t, t + 2) + ":");
            std::string l = "   " + countOf(scores_[t], "point");
            if (bagsOn()) l += ", " + countOf(bags_[t], "bag");
            sc.sidebar.push_back(l);
            // The side's bid only once both partners have bid.
            if (bids_[t] >= 0 && bids_[t + 2] >= 0)
                sc.sidebar.push_back("   bid " + std::to_string(teamBid(t)) + ", won " +
                                     std::to_string(won_[t] + won_[t + 2]));
            else if (phase_ == kBidding)
                sc.sidebar.push_back("   still bidding");
        }
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer < 0 || viewer > 3 || waitingOn().empty() || waitingOn()[0] != viewer) return r;
        const auto shown = sortedHand(hands_[static_cast<size_t>(viewer)]);
        auto act = [&](const Action& a) {
            if (isLegal(a)) {
                r.act = true;
                r.action = a;
                sel.clear();
            }
        };
        if (p.kind == Pick::CardPick && p.zone == kZoneHand && p.index >= 0 && p.index < static_cast<int>(shown.size())) {
            if (phase_ == kExchanging) toggle(sel, p, 2);
            else if (phase_ == kPlaying) act({kPlay, viewer, {shown[static_cast<size_t>(p.index)]}});
        } else if (p.kind == Pick::ButtonPick) {
            if (p.button == kBtnBlind) act({kBlind, viewer, {1}});
            else if (p.button == kBtnLook) act({kBlind, viewer, {0}});
            else if (p.button == kBtnPass) {
                const auto cards = selectedCards(sel, kZoneHand, shown);
                if (cards.size() == 2) act({kExchange, viewer, cards});
            } else if (p.button >= kBtnBid && p.button <= kBtnBid + 13) {
                act({kBid, viewer, {p.button - kBtnBid}});
            }
        }
        return r;
    }

protected:
    void doApply(const Action& a) override {
        auto& hand = hands_[static_cast<size_t>(a.seat)];
        switch (a.type) {
        case kBlind:
            if (a.args[0] == 1) {
                bids_[a.seat] = 0;
                blind_[a.seat] = true;
                looked_[a.seat] = true;
                note(seatName(a.seat) + " bids Blind Nil!");
                nextBidder();
            } else {
                looked_[a.seat] = true;
            }
            return;
        case kBid:
            bids_[a.seat] = a.args[0];
            note(seatName(a.seat) + " bids " + bidText(a.seat) + ".");
            nextBidder();
            return;
        case kExchange: {
            const auto e = exchanges_.front();
            const std::vector<Card> cs = {a.args[0], a.args[1]};
            removeCards(hand, cs);
            for (Card c : cs) hands_[static_cast<size_t>(e.second)].push_back(c);
            for (Card c : cs) known_[static_cast<size_t>(a.seat)].push_back({e.second, c});
            note(seatName(a.seat) + " passes two cards to " + seatName(e.second) + ".");
            note("You passed " + listCards(cs) + ".", a.seat);
            note(seatName(a.seat) + " passed you " + listCards(cs) + ".", e.second);
            exchanges_.erase(exchanges_.begin());
            if (exchanges_.empty()) beginPlay();
            return;
        }
        case kPlay: {
            const Card c = a.args[0];
            removeCards(hand, {c});
            note(seatName(a.seat) + " plays the " + cardName(c) + ".");
            noteFollow(a.seat, c, kRules);
            if (suitOf(c) == kSpades && !broken_) {
                broken_ = true;
                note("Spades are broken.");
            }
            trick_.push_back({a.seat, c});
            if (trick_.size() < 4) {
                turn_ = (turn_ + 1) % 4;
                return;
            }
            const int w = tricks::winner(trick_, kRules);
            ++won_[w];
            note(seatName(w) + " wins the trick.");
            for (const Play& p : trick_) played_ |= tricks::bit(p.second);
            lastTrick_ = trick_;
            lastWinner_ = w;
            trick_.clear();
            turn_ = w;
            if (hands_[static_cast<size_t>(w)].empty()) endHand();
            return;
        }
        }
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // Other hands are unknown, except cards this seat passed in a blind
        // nil exchange. A seat that hasn't looked doesn't know its own hand.
        const auto& known = known_[static_cast<size_t>(seat)];
        std::vector<std::vector<Card*>> slots(4);
        for (int s = 0; s < 4; ++s) {
            if (s == seat && looked_[seat]) continue;
            for (Card& c : hands_[static_cast<size_t>(s)]) {
                bool fixed = false;
                for (const auto& k : known) fixed = fixed || (k.first == s && k.second == c);
                if (!fixed) slots[static_cast<size_t>(s)].push_back(&c);
            }
        }
        shuffleHidden(slots, kRules, rng);
    }

    Action normalAction(int seat, tabletop::Rng& rng) const override { return aiAction(seat, 2, rng); }
    long long handValue(int seat) const override { return lastGain_[seat % 2] - lastGain_[1 - seat % 2]; }

private:
    int scores_[2] = {0, 0}, bags_[2] = {0, 0}, lastGain_[2] = {0, 0};
    int bids_[4] = {-1, -1, -1, -1}, won_[4] = {0, 0, 0, 0};
    bool blind_[4] = {false, false, false, false}, looked_[4] = {true, true, true, true};
    std::vector<std::pair<int, int>> exchanges_;                     // (from, to) still to pass
    std::vector<std::vector<std::pair<int, Card>>> known_ = std::vector<std::vector<std::pair<int, Card>>>(4);
    int dealer_ = 0, handNo_ = 0, bidsMade_ = 0;
    bool broken_ = false;
    Phase phase_ = kBidding;

    int target() const {
        static const int v[] = {500, 250, 300, 1000};
        return v[std::clamp(setup_.opt(kOptTarget), 0, 3)];
    }
    bool nilOn() const { return setup_.opt(kOptNil) == 0; }
    bool bagsOn() const { return setup_.opt(kOptBags) == 0; }
    bool breakAnyTime() const { return setup_.opt(kOptBreaking) == 1; }
    int losingScore() const { return setup_.opt(kOptLosing) == 1 ? -500 : setup_.opt(kOptLosing) == 2 ? -200 : 0; }
    bool isNil(int s) const { return bids_[s] == 0; }
    std::string bidText(int s) const {
        if (bids_[s] < 0) return "?";
        if (bids_[s] == 0) return blind_[s] ? "blind nil" : "nil";
        return std::to_string(bids_[s]);
    }
    int teamBid(int t) const { return std::max(0, bids_[t]) + std::max(0, bids_[t + 2]); }
    // Tricks that count towards the side's bid (not those of a nil bidder).
    int contractTricks(int t) const { return (isNil(t) ? 0 : won_[t]) + (isNil(t + 2) ? 0 : won_[t + 2]); }

    bool blindAllowed(int seat) const {
        const int mode = setup_.opt(kOptBlind);
        if (mode == 1 || !nilOn()) return false;
        if (blind_[(seat + 2) % 4]) return false; // one blind nil per side
        const int t = seat % 2;
        return mode == 2 || scores_[1 - t] - scores_[t] >= 100;
    }

    int winningTeam() const {
        const int low = losingScore();
        if (low < 0 && (scores_[0] <= low) != (scores_[1] <= low)) return scores_[0] <= low ? 1 : 0;
        return scores_[1] > scores_[0] ? 1 : 0;
    }

    void startHand() {
        ++handNo_;
        dealer_ = (dealer_ + 1) % 4;
        std::vector<Card> deck = makeDeck();
        rng_.shuffle(deck);
        hands_.assign(4, {});
        for (size_t i = 0; i < deck.size(); ++i) hands_[(static_cast<size_t>(dealer_) + 1 + i) % 4].push_back(deck[i]);
        trick_.clear();
        lastTrick_.clear();
        lastWinner_ = -1;
        played_ = 0;
        voids_.assign(4, 0);
        broken_ = false;
        exchanges_.clear();
        known_.assign(4, {});
        for (int s = 0; s < 4; ++s) {
            bids_[s] = -1;
            won_[s] = 0;
            blind_[s] = false;
            looked_[s] = true;
        }
        for (int s = 0; s < 4; ++s) looked_[s] = !blindAllowed(s);
        bidsMade_ = 0;
        phase_ = kBidding;
        turn_ = (dealer_ + 1) % 4;
        note("Hand " + std::to_string(handNo_) + ": " + seatName(dealer_) + " deals.");
    }

    void nextBidder() {
        looked_[turn_] = true;
        if (++bidsMade_ < 4) {
            turn_ = (turn_ + 1) % 4;
            return;
        }
        for (int s = 0; s < 4; ++s)
            if (blind_[s]) {
                exchanges_.push_back({s, (s + 2) % 4});
                exchanges_.push_back({(s + 2) % 4, s});
            }
        if (!exchanges_.empty()) phase_ = kExchanging;
        else beginPlay();
    }

    void beginPlay() {
        phase_ = kPlaying;
        turn_ = (dealer_ + 1) % 4;
    }

    std::vector<Card> legalPlays(int seat) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        if (trick_.empty()) {
            if (broken_ || breakAnyTime()) return hand;
            std::vector<Card> v;
            for (Card c : hand)
                if (suitOf(c) != kSpades) v.push_back(c);
            return v.empty() ? hand : v;
        }
        return tricks::mayFollow(hand, suitOf(trick_[0].second), kRules);
    }

    void endHand() {
        ++handsDone_;
        std::ostringstream sum;
        sum << "End of hand " << handNo_ << "\n";
        int gain[2] = {0, 0};
        for (int t = 0; t < 2; ++t) {
            const std::string name = tricks::pairName(*this, t, t + 2);
            sum << "\n" << name << ":\n";
            const int bid = teamBid(t), got = contractTricks(t);
            int newBags = 0;
            if (bid > 0) {
                if (got >= bid) {
                    gain[t] += 10 * bid + (got - bid);
                    newBags += got - bid;
                    sum << "  bid " << bid << ", won " << got << ": +" << 10 * bid + (got - bid) << "\n";
                } else {
                    gain[t] -= 10 * bid;
                    sum << "  bid " << bid << ", won only " << got << ": -" << 10 * bid << "\n";
                }
            }
            for (int s : {t, t + 2}) {
                if (!isNil(s)) continue;
                const int v = blind_[s] ? 200 : 100;
                if (won_[s] == 0) {
                    gain[t] += v;
                    sum << "  " << seatName(s) << " made " << (blind_[s] ? "blind nil" : "nil") << ": +" << v << "\n";
                } else {
                    gain[t] -= v;
                    gain[t] += won_[s]; // the nil bidder's tricks count as bags
                    newBags += won_[s];
                    sum << "  " << seatName(s) << " failed " << (blind_[s] ? "blind nil" : "nil") << ": -" << v
                        << " (+" << won_[s] << " in bags)\n";
                }
            }
            if (bagsOn()) {
                bags_[t] += newBags;
                while (bags_[t] >= 10) {
                    bags_[t] -= 10;
                    gain[t] -= 100;
                    sum << "  10 bags: -100\n";
                }
            }
            scores_[t] += gain[t];
            lastGain_[t] = gain[t];
            sum << "  total " << scores_[t] << (bagsOn() ? " (" + std::to_string(bags_[t]) + " bags)" : "") << "\n";
            note(name + (gain[t] >= 0 ? " score +" : " score ") + std::to_string(gain[t]) + ".");
        }
        const int hi = std::max(scores_[0], scores_[1]);
        const int low = losingScore();
        const bool lost = low < 0 && (scores_[0] <= low || scores_[1] <= low);
        if ((hi >= target() || lost) && scores_[0] != scores_[1]) {
            phase_ = kOver;
            sum << "\n" << resultText();
            note(resultText());
            notePause(sum.str());
            return;
        }
        if (hi >= target() || lost) sum << "\nThe scores are tied: one more hand.";
        notePause(sum.str());
        startHand();
    }

    // ---- Computer players -----------------------------------------------------

    bool chooseBlind(int seat, int level) const {
        if (level <= 1 || !blindAllowed(seat)) return false;
        const int t = seat % 2;
        // Only when far behind and the other side is close to winning.
        return scores_[1 - t] - scores_[t] >= 200 && scores_[1 - t] >= target() - 120;
    }

    int heuristicBid(int seat, int level) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        if (level <= 1) {
            int n = 0, spades = 0;
            for (Card c : hand) {
                n += rankOf(c) >= kKing;
                spades += suitOf(c) == kSpades;
            }
            return std::clamp(n + std::max(0, spades - 3), 1, 13);
        }
        const int est = tricks::estimateTricks10(hand, kSpades, 4);
        int topSpade = 0, spades = 0, highOther = 0;
        for (Card c : hand) {
            if (suitOf(c) == kSpades) {
                ++spades;
                topSpade = std::max(topSpade, rankOf(c));
            } else if (rankOf(c) >= kKing) {
                ++highOther;
            }
        }
        const int partner = (seat + 2) % 4;
        if (nilOn() && !isNil(partner) && est <= 12 && topSpade <= 10 && spades <= 3 && highOther == 0) return 0;
        int b = (est + 4) / 10;
        // Partner bid nil: we must cover, so bid our tricks without padding.
        return std::clamp(b, 1, 13);
    }

    std::vector<int> chooseExchange(int seat) const {
        auto hand = hands_[static_cast<size_t>(seat)];
        const auto& e = exchanges_.front();
        // The blind nil bidder passes its strongest cards; its partner returns its weakest.
        const bool give = blind_[seat];
        (void)e;
        std::stable_sort(hand.begin(), hand.end(), [](Card a, Card b) {
            return tricks::strength(a, kRules) > tricks::strength(b, kRules);
        });
        if (give) return {hand[0], hand[1]};
        return {hand[hand.size() - 1], hand[hand.size() - 2]};
    }

    Card heuristicPlay(int seat, int level, tabletop::Rng& rng) const {
        const int team = seat % 2, partner = (seat + 2) % 4;
        tricks::PlayView v;
        v.hand = &hands_[static_cast<size_t>(seat)];
        v.legal = legalPlays(seat);
        v.trick = &trick_;
        v.rules = kRules;
        v.seat = seat;
        v.partner = partner;
        v.inTrick = 4;
        v.unseen = unseenBy(seat, ~tricks::Mask(0));
        int want = +1;
        const int played = static_cast<int>(lastTrickCount());
        const int left = 13 - played;
        if (isNil(seat)) {
            want = -1;
        } else {
            const int need = teamBid(team) - contractTricks(team);
            const int oppNeed = teamBid(1 - team) - contractTricks(1 - team);
            if (need > 0) want = +1;
            else if (oppNeed > 0 && oppNeed <= left) want = +1;
            else want = bagsOn() ? -1 : +1;
            // Cover a partner's nil: overtake them.
            if (isNil(partner) && won_[partner] == 0) {
                bool partnerPlayed = false;
                for (const Play& p : trick_) partnerPlayed = partnerPlayed || p.first == partner;
                const bool partnerWinning =
                    !trick_.empty() && trick_[static_cast<size_t>(tricks::winningIndex(trick_, kRules))].first == partner;
                if (!partnerPlayed || partnerWinning) {
                    want = +1;
                    v.partner = -1;
                }
            }
            // Let a nil opponent win the trick they are winning.
            if (!trick_.empty() && level >= 2) {
                const int w = trick_[static_cast<size_t>(tricks::winningIndex(trick_, kRules))].first;
                if (w % 2 != team && isNil(w) && won_[w] == 0) want = -1;
            }
        }
        return tricks::choosePlay(v, want, level, rng);
    }

    int lastTrickCount() const { return won_[0] + won_[1] + won_[2] + won_[3]; }

    friend std::vector<int> tricks::spadesScores(const Match& m);
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Spades>(s); }

} // namespace

namespace tricks {
std::unique_ptr<Match> rigSpades(const Setup& s, const Rig& r) { return std::make_unique<Spades>(s, r); }
std::vector<int> spadesScores(const Match& m) { return static_cast<const Spades&>(m).scoreList(); }
} // namespace tricks

const GameInfo& spadesInfo() {
    static const GameInfo info{
        "spades",
        "Spades",
        "Trick-taking",
        "Partners bid and take tricks; spades are always trumps.",
        4,
        4,
        4,
        false,
        {
            {"target", "Game", "The score a side needs to win.", {"500", "250", "300", "1000"}, 0},
            {"nil", "Nil bids", "A bid to win no tricks at all: +100 if made, -100 if not.", {"Allowed", "Not allowed"}, 0},
            {"blindnil", "Blind nil", "Nil bid before looking at your cards: +200 or -200, with a two-card swap.",
             {"When 100 behind", "Not allowed", "Any time"}, 0},
            {"bags", "Bag penalty", "Every 10 overtricks (bags) a side collects cost it 100 points.", {"On", "Off"}, 0},
            {"breaking", "Leading spades", "When spades may be led.", {"After spades are broken", "Any time"}, 0},
            {"losing", "Losing score", "A side whose score falls this low loses at once.", {"None", "-500", "-200"}, 0},
        },
        &create,
        17, // tutorialSeed: you bid or lead first, with a hand that shows the main moves
    };
    return info;
}

} // namespace ct
