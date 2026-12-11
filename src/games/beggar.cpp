// Beggar My Neighbour (docs/rules/beggar.md): 2-4 players turn cards to a
// centre pile; an Ace or court card must be paid for, and whoever played the
// last one takes the pile. No decisions: the person presses Turn.
#include <algorithm>

#include "cards/table.hpp"
#include "families/familygames/familygames.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using family::cardCount;

enum Opt { kOptLength };
enum ActType { kTurn = 0 };
enum Phase { kPlaying, kOver };
enum ZoneId { kZoneCentrePile = 1, kZonePile = 100 }; // kZonePile + seat
enum ButtonId { kBtnTurn = 1 };

constexpr int kLimits[] = {0, 300, 600, 1200};

// What an Ace or court card asks for: 4, 3, 2, 1; 0 for an ordinary card.
int payFor(Card c) {
    switch (rankOf(c)) {
    case kAce: return 4;
    case kKing: return 3;
    case kQueen: return 2;
    case kJack: return 1;
    default: return 0;
    }
}

class Beggar : public Match {
public:
    explicit Beggar(const Setup& s) : Match(s) {
        reset();
        std::vector<Card> deck = makeDeck();
        rng_.shuffle(deck);
        const int n = seats();
        // Dealt one at a time from the dealer's left (the dealer is the last seat).
        for (size_t i = 0; i < deck.size(); ++i) piles_[i % static_cast<size_t>(n)].push_back(deck[i]);
        for (int k = 0; k < n; ++k) unknown_[static_cast<size_t>(k)] = static_cast<int>(piles_[static_cast<size_t>(k)].size());
        say("The cards are dealt face down: " + cardCount(static_cast<int>(piles_[0].size())) + " to " + seatName(0) +
            (n > 2 ? " and the rest as even as they go." : " and " + std::to_string(piles_[1].size()) + " to " + seatName(1) + "."));
        turn_ = 0;
    }
    Beggar(const Setup& s, const family::Position& p) : Match(s) {
        reset();
        piles_ = p.hands;
        piles_.resize(static_cast<size_t>(seats()));
        for (int k = 0; k < seats(); ++k) unknown_[static_cast<size_t>(k)] = static_cast<int>(piles_[static_cast<size_t>(k)].size());
        centre_ = p.table;
        turn_ = p.turn;
        owed_ = p.owed;
        payee_ = p.payee;
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Beggar>(*this); }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        if (phase_ == kOver) return {};
        return {turn_};
    }

    bool isLegal(const Action& a) const override {
        return phase_ == kPlaying && a.type == kTurn && a.seat == turn_ && a.args.empty() && !pile(a.seat).empty();
    }

    std::vector<Action> legalActions(int seat) const override {
        if (phase_ != kPlaying || seat != turn_) return {};
        return {{kTurn, seat, {}}};
    }

    // The players still in by cards held, then the others, last out last.
    std::vector<int> standings() const override {
        std::vector<int> in;
        for (int s = 0; s < seats(); ++s)
            if (std::find(out_.begin(), out_.end(), s) == out_.end()) in.push_back(s);
        std::stable_sort(in.begin(), in.end(), [&](int a, int b) { return pile(a).size() > pile(b).size(); });
        for (auto it = out_.rbegin(); it != out_.rend(); ++it) in.push_back(*it);
        return in;
    }

    std::vector<int> winners() const override {
        const auto st = standings();
        std::vector<int> w;
        for (int s : st)
            if (pile(s).size() == pile(st[0]).size() && std::find(out_.begin(), out_.end(), s) == out_.end()) w.push_back(s);
        return w.empty() ? std::vector<int>{st[0]} : w;
    }

    std::string resultText() const override {
        const auto w = winners();
        const std::string after = " after " + countOf(turned_, "card") + " turned";
        if (w.size() > 1) return family::listNames(*this, w) + " tie with " + cardCount(static_cast<int>(pile(w[0]).size())) + after + "!";
        if (stopped_) return seatName(w[0]) + " wins with " + cardCount(static_cast<int>(pile(w[0]).size())) + after + "!";
        return seatName(w[0]) + " wins all the cards!";
    }

    // Cards held; a player who ran out says when ("went out 2nd").
    std::string resultScore(int s) const override {
        const auto it = std::find(out_.begin(), out_.end(), s);
        if (it == out_.end()) return cardCount(static_cast<int>(pile(s).size()));
        return family::wentOut(static_cast<int>(it - out_.begin()) + 1);
    }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int v = viewer < 0 ? 0 : viewer;
        const int o = (v + 1) % seats();
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Beggar My Neighbour. There are no choices to make: you take turns turning the top "
                     "card of your pile onto the centre, and whoever ends up with all the cards wins.",
                     kPointNothing});
        t.push_back({"This is your pile, face down. Card Table shows you its top card, the next one you will turn. "
                     "Press Turn (or click the pile) to turn it.",
                     kZonePile + v});
        t.push_back({"This is " + seatName(o) + "'s pile.", kZonePile + o});
        t.push_back({"Cards are turned onto the centre pile. Twos to Tens are ordinary. When someone turns an Ace, "
                     "King, Queen or Jack, the next player must pay: 4 cards for an Ace, 3 for a King, 2 for a Queen "
                     "and 1 for a Jack.",
                     kZoneCentrePile});
        t.push_back({"If all the payment is ordinary cards, the player who turned the Ace or court card takes the "
                     "whole centre pile under their own. If a payment card is another Ace or court card, the payment "
                     "stops and the next player must pay for that one instead.",
                     kZoneCentrePile});
        t.push_back({"A player who runs out of cards is out.", kPointTags});
        t.push_back({"Who must pay, and how much, is shown here.", kPointSidebar});
        t.push_back({"Every card turned is written here, newest at the bottom.", kPointLog});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        if (seat != turn_) return "Waiting for " + seatName(turn_) + " to turn a card.";
        // About the card you are about to turn (Card Table shows you it).
        const Card top = pile(seat).empty() ? kNoCard : pile(seat).front();
        const int pay = top == kNoCard ? 0 : payFor(top);
        const int next = nextHolder(seat);
        const std::string payer = next < 0 ? std::string("the next player") : seatName(next);
        std::string t = "Your turn: press Turn to turn the top card of your pile";
        t += top == kNoCard ? ". " : ", the " + cardName(top) + ". ";
        if (owed_ > 0) {
            t += "You are paying " + seatName(payee_) + " for the " + cardName(payCard_) + ": " + countOf(owed_, "more card") + ". ";
            if (pay > 0)
                t += "Your " + std::string(rankName(rankOf(top))) + " stops the payment: " + payer + " must pay you " + std::to_string(pay) + ".";
            else
                t += "An ordinary card counts towards the payment. Turn an Ace or court card and the payment stops: then " +
                     payer + " must pay you.";
        } else if (pay > 0) {
            t += "Nobody owes anything, and your " + std::string(rankName(rankOf(top))) + " must be paid for: " + payer + " must pay you " +
                 std::to_string(pay) + ".";
        } else {
            t += "Nobody owes anything, and it is an ordinary card, so it just goes on the centre pile.";
        }
        return t;
    }

    // ---- Computer players ---------------------------------------------------

    // Nothing to decide: every level turns its card.
    Action aiAction(int seat, int, tabletop::Rng&) const override { return {kTurn, seat, {}}; }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        (void)sel;
        Scene sc;
        const int n = seats();
        const bool seated = viewer >= 0 && viewer < n;
        const auto active = waitingOn();
        for (int s = 0; s < n; ++s) {
            const family::PileSpot sp = family::pileSpot(s, viewer, n);
            const bool out = std::find(out_.begin(), out_.end(), s) != out_.end();
            sc.zones.push_back(family::pileZone(kZonePile + s, pile(s), s == viewer, sp, s == viewer ? "Your pile" : ""));
            SeatTag t;
            t.seat = s;
            t.x = sp.tx;
            t.y = sp.ty;
            t.active = std::find(active.begin(), active.end(), s) != active.end();
            t.line2 = out ? "Out" : cardCount(static_cast<int>(pile(s).size()));
            if (owed_ > 0 && s == payee_) t.line2 += "  (is owed)";
            sc.tags.push_back(t);
        }

        // The centre: the last few cards turned, fanned so the run shows.
        Zone c;
        c.id = kZoneCentrePile;
        c.lay = Lay::Fan;
        const size_t show = std::min<size_t>(centre_.size(), 8);
        const int k = static_cast<int>(show);
        const float step = kCardW * 0.62f;
        const float width = k > 0 ? kCardW + step * static_cast<float>(k - 1) : kCardW;
        c.x = kScreenW / 2 - width / 2;
        c.y = n == 2 ? 230 : 250;
        c.w = width;
        c.showEmpty = true;
        c.label = "Centre: " + cardCount(static_cast<int>(centre_.size()));
        for (size_t i = centre_.size() - show; i < centre_.size(); ++i) {
            SceneCard sc1{centre_[i], true};
            sc1.glow = owed_ > 0 && centre_[i] == payCard_;
            c.cards.push_back(sc1);
        }
        sc.zones.push_back(c);

        const bool myTurn = seated && phase_ == kPlaying && viewer == turn_;
        if (myTurn) sc.buttons.push_back({kBtnTurn, "Turn"});

        if (phase_ == kOver) sc.prompt = resultText();
        else if (myTurn) sc.prompt = owed_ > 0 ? "Pay " + seatName(payee_) + ": " + std::to_string(owed_) + " more - press Turn."
                                               : "Your turn: press Turn.";
        else sc.prompt = owed_ > 0 ? seatName(turn_) + " pays " + seatName(payee_) + "." : seatName(turn_) + " turns a card.";

        if (owed_ > 0) {
            sc.sidebar.push_back(seatName(payee_) + " turned the " + cardName(payCard_));
            sc.sidebar.push_back(seatName(turn_) + " must pay " + std::to_string(owed_) + " more");
        } else {
            sc.sidebar.push_back("Nothing to pay");
        }
        sc.sidebar.push_back("Pay: Ace 4, King 3, Queen 2, Jack 1");
        sc.sidebar.push_back("Cards turned: " + std::to_string(turned_));
        if (limit() > 0) sc.sidebar.push_back("Stops after " + std::to_string(limit()) + " cards");
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer < 0 || viewer >= seats() || phase_ != kPlaying || viewer != turn_) return r;
        if ((p.kind == Pick::ButtonPick && p.button == kBtnTurn) || p.zone == kZonePile + viewer) {
            const Action a{kTurn, viewer, {}};
            if (isLegal(a)) {
                r.act = true;
                r.action = a;
                sel.clear();
            }
        }
        return r;
    }

protected:
    void doApply(const Action& a) override {
        const int s = a.seat;
        auto& mine = piles_[static_cast<size_t>(s)];
        const Card c = mine.front();
        mine.erase(mine.begin());
        if (unknown_[static_cast<size_t>(s)] > 0) --unknown_[static_cast<size_t>(s)];
        centre_.push_back(c);
        ++turned_;
        const int pay = payFor(c);
        if (pay > 0) {
            owed_ = pay;
            payee_ = s;
            payCard_ = c;
            const int t = nextHolder(s);
            if (t < 0) { // nobody left to pay
                say(seatName(s) + " turns the " + cardName(c) + ", and nobody is left to pay.");
                take(s);
                return;
            }
            say(seatName(s) + " turns the " + cardName(c) + ": " + seatName(t) + " must pay " + std::to_string(pay) + ".");
            turn_ = t;
        } else if (owed_ > 0) {
            --owed_;
            say(seatName(s) + " pays the " + cardName(c) + (owed_ > 0 ? " (" + std::to_string(owed_) + " more)." : "."));
            if (owed_ == 0) {
                take(payee_);
                return;
            }
            if (mine.empty()) {
                // Out of cards while paying: the next player pays the rest, or
                // if that is the player owed, they take the pile.
                const int t = nextHolder(s);
                if (t < 0 || t == payee_) {
                    say(seatName(s) + " has nothing left to pay with.");
                    take(payee_);
                    return;
                }
                say(seatName(s) + " has nothing left to pay with; " + seatName(t) + " pays the rest.");
                turn_ = t;
            }
        } else {
            say(seatName(s) + " turns the " + cardName(c) + ".");
            const int t = nextHolder(s);
            turn_ = t < 0 ? s : t;
        }
        checkOut();
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // The cards still in each pile from the deal have never been seen:
        // they could be in any order and any pile. The seat keeps its own
        // top card; cards taken from the centre were seen by all.
        std::vector<Card*> slots;
        for (int s = 0; s < seats(); ++s) {
            auto& p = piles_[static_cast<size_t>(s)];
            const int u = unknown_[static_cast<size_t>(s)];
            for (int i = s == seat ? 1 : 0; i < u; ++i) slots.push_back(&p[static_cast<size_t>(i)]);
        }
        shuffleSlots(slots, rng);
    }

private:
    std::vector<std::vector<Card>> piles_; // top first
    std::vector<int> unknown_;             // per pile: how many cards from the top are still unseen from the deal
    std::vector<Card> centre_;             // bottom first
    std::vector<int> out_;                 // in the order they went out

public:
    bool seatOut(int s) const override { return std::find(out_.begin(), out_.end(), s) != out_.end(); }

private:
    Phase phase_ = kPlaying;
    int turn_ = 0;
    int owed_ = 0, payee_ = -1;
    Card payCard_ = kNoCard;
    int turned_ = 0;
    bool stopped_ = false; // ended by the card limit

    int limit() const {
        const int o = setup_.opt(kOptLength);
        return o >= 0 && o < 4 ? kLimits[o] : 0;
    }
    const std::vector<Card>& pile(int s) const { return piles_[static_cast<size_t>(s)]; }

    void reset() {
        const auto n = static_cast<size_t>(seats());
        piles_.assign(n, {});
        unknown_.assign(n, 0);
        centre_.clear();
        out_.clear();
        phase_ = kPlaying;
    }

    // The next seat after s with cards (-1: nobody but s).
    int nextHolder(int s) const {
        const int n = seats();
        for (int i = 1; i < n; ++i) {
            const int t = (s + i) % n;
            if (!pile(t).empty()) return t;
        }
        return -1;
    }

    void take(int s) {
        auto& p = piles_[static_cast<size_t>(s)];
        const int k = static_cast<int>(centre_.size());
        p.insert(p.end(), centre_.begin(), centre_.end());
        centre_.clear();
        owed_ = 0;
        payee_ = -1;
        payCard_ = kNoCard;
        say(seatName(s) + " takes the pile (" + cardCount(k) + ").");
        turn_ = s;
        checkOut();
        if (phase_ == kPlaying && limit() > 0 && turned_ >= limit()) finish(true);
    }

    // Players with no cards are out (except one who is owed a payment).
    void checkOut() {
        int left = 0;
        for (int s = 0; s < seats(); ++s) {
            const bool waiting = owed_ > 0 && s == payee_;
            if (pile(s).empty() && !waiting) {
                if (std::find(out_.begin(), out_.end(), s) == out_.end()) {
                    out_.push_back(s);
                    say(seatName(s) + " has no cards left and is out.");
                }
            } else {
                ++left;
            }
        }
        if (left <= 1) finish(false);
    }

    // No end-of-hand box: the result box gives the cards each player holds
    // and why the game ended.
    void finish(bool stopped) {
        phase_ = kOver;
        stopped_ = stopped;
        if (!stopped && !centre_.empty()) {
            // Whoever is left gathers what is in the middle.
            for (int s = 0; s < seats(); ++s)
                if (std::find(out_.begin(), out_.end(), s) == out_.end()) {
                    auto& p = piles_[static_cast<size_t>(s)];
                    p.insert(p.end(), centre_.begin(), centre_.end());
                    centre_.clear();
                    break;
                }
        }
        if (stopped) say("The game stops after " + countOf(turned_, "card") + " turned: the most cards wins.");
        say(resultText());
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Beggar>(s); }

} // namespace

namespace family {
std::unique_ptr<Match> beggarAt(const Setup& s, const Position& p) { return std::make_unique<Beggar>(s, p); }
} // namespace family

const GameInfo& beggarInfo() {
    static const GameInfo info{
        "beggar",
        "Beggar My Neighbour",
        "Family games",
        "Turn cards over and win the pile with court cards.",
        2,
        4,
        2,
        false,
        {
            {"length", "Length of the game",
             "Play until one player has every card, or stop after a set number of cards turned: then the most cards wins.",
             {"Until one has all the cards", "Stop after 300 cards", "Stop after 600 cards", "Stop after 1200 cards"}, 0},
        },
        &create,
        17, // you win a pile after seven cards
    };
    return info;
}

} // namespace ct
