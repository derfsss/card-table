// Old Maid (docs/rules/oldmaid.md): 2-6 players pair off their cards, drawing
// blind from their neighbour's hand; whoever is left with the odd Queen loses.
#include <algorithm>
#include <sstream>

#include "cards/table.hpp"
#include "families/familygames/familygames.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using family::cardCount;
using family::listCards;

enum Opt { kOptOdd, kOptPairs, kOptResult };
enum ActType { kDraw = 0 };
enum Phase { kPlaying, kOver };
enum ZoneId { kZonePairs = 1 };

class OldMaid : public Match {
public:
    explicit OldMaid(const Setup& s) : Match(s) {
        reset();
        std::vector<Card> deck = makeDeck();
        deck.erase(std::find(deck.begin(), deck.end(), removedCard()));
        rng_.shuffle(deck);
        const int n = seats();
        for (size_t i = 0; i < deck.size(); ++i) hands_[i % static_cast<size_t>(n)].push_back(deck[i]);
        say("The " + cardName(removedCard()) + " is taken out of the pack, and the rest are dealt.");
        for (int k = 0; k < n; ++k) {
            discardPairs(k, true);
            rng_.shuffle(hands_[static_cast<size_t>(k)]);
        }
        for (int k = 0; k < n; ++k)
            if (hands_[static_cast<size_t>(k)].empty()) goOut(k);
        turn_ = n - 1; // the dealer offers first: the next seat with cards draws
        nextTurn();
    }
    OldMaid(const Setup& s, const family::Position& p) : Match(s) {
        reset();
        hands_ = p.hands;
        hands_.resize(static_cast<size_t>(seats()));
        for (int k = 0; k < seats(); ++k)
            if (hands_[static_cast<size_t>(k)].empty()) goOut(k);
        turn_ = p.turn;
        if (holders() <= 1) finish();
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<OldMaid>(*this); }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        if (phase_ == kOver) return {};
        return {turn_};
    }

    bool isLegal(const Action& a) const override {
        if (phase_ != kPlaying || a.type != kDraw || a.seat != turn_ || a.args.size() != 1) return false;
        const int g = giver();
        return g >= 0 && a.args[0] >= 0 && a.args[0] < static_cast<int>(hands_[static_cast<size_t>(g)].size());
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (phase_ != kPlaying || seat != turn_) return v;
        const int g = giver();
        if (g < 0) return v;
        for (int i = 0; i < static_cast<int>(hands_[static_cast<size_t>(g)].size()); ++i) v.push_back({kDraw, seat, {i}});
        return v;
    }

    // Normal rules: first out first, the Old Maid's holder last. Reversed:
    // the holder first, then the others in the order they went out.
    std::vector<int> standings() const override {
        std::vector<int> order = out_;
        for (int s = 0; s < seats(); ++s)
            if (std::find(order.begin(), order.end(), s) == order.end()) order.push_back(s);
        if (holderWins() && loser_ >= 0) {
            order.erase(std::find(order.begin(), order.end(), loser_));
            order.insert(order.begin(), loser_);
        }
        return order;
    }

    // Everyone who is safe wins (with the reversed rule, only the holder).
    std::vector<int> winners() const override {
        if (loser_ < 0) return Match::winners();
        if (holderWins()) return {loser_};
        std::vector<int> w;
        for (int s : standings())
            if (s != loser_) w.push_back(s);
        return w;
    }

    std::string resultText() const override {
        if (loser_ < 0) return "";
        const std::string card = oddCard() != kNoCard ? cardName(oddCard()) : oddName();
        if (holderWins()) return seatName(loser_) + " holds the " + card + " and wins!";
        return seatName(loser_) + " is left with the " + card + " and loses!";
    }

    // The result box: the order the others went out, and who held the odd card.
    std::string resultScore(int s) const override {
        if (s == loser_) return (holderWins() ? "held the " : "left with the ") + oddName();
        const auto it = std::find(out_.begin(), out_.end(), s);
        return it == out_.end() ? std::string() : family::wentOut(static_cast<int>(it - out_.begin()) + 1);
    }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int v = viewer < 0 ? 0 : viewer;
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to " + gameName() + ". One " + rankWordOdd() + " was taken out of the pack, so one " +
                         rankWordOdd() + " can never be paired: that card is the " + oddName() + ". Pair off your cards, " +
                         (holderWins() ? "and try to be the one left holding it - here the holder wins!"
                                       : "and don't be the one left holding it at the end."),
                     kPointNothing});
        t.push_back({std::string("These are your cards. Pairs ") + (colourPairs() ? "(two cards of the same rank and colour) "
                                                                                    : "(two cards of the same rank) ") +
                         "were put down at the start; what's left are single cards.",
                     kZoneHand});
        const int g = previousHolder(v);
        if (g >= 0 && g != v)
            t.push_back({"On your turn you draw one card, without looking, from " + seatName(g) +
                             "'s hand - the player on your right. Just click one of their cards.",
                         kZoneOpponent + g});
        t.push_back({"If the card you draw pairs one of yours, the pair is put down here for you. If not, you keep "
                     "it. Then the player on your left draws from you.",
                     kZonePairs});
        t.push_back({"A player who gets rid of all their cards is safe and drops out. The last player holding a card "
                     "has the " + oddName() + ".",
                     kPointTags});
        t.push_back({"How many cards each player holds, and which pairs are gone, are listed here.", kPointSidebar});
        t.push_back({"Every draw and pair is written here, newest at the bottom. Only you see which card you drew.",
                     kPointLog});
        t.push_back({"When it is your turn the prompt says whose hand to draw from.", kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        if (seat != turn_) return "Waiting for " + seatName(turn_) + " to draw.";
        const int g = giver();
        std::string t = "Your turn: draw one card from " + seatName(g) + "'s hand (" +
                        cardCount(static_cast<int>(hands_[static_cast<size_t>(g)].size())) +
                        "). You can't see them, so any card is as good as another: just click one. ";
        if (hasOdd(seat)) {
            t += "You are holding the " + oddName() + " yourself (the " + cardName(oddCardIn(seat)) + "), so " +
                 (holderWins() ? "you hope to keep it." : "you hope the next player draws it from you.");
        } else if (oddCard() != kNoCard && hasCard(hands_[static_cast<size_t>(g)], oddCard()) && knownBy_[static_cast<size_t>(oddCard())] == seat) {
            t += seatName(g) + " has the " + oddName() + ": you know, because they drew it from you.";
        } else {
            t += "If the card pairs one of yours, the pair goes down for you.";
        }
        return t;
    }

    // ---- Computer players ---------------------------------------------------

    // The cards are face down and shuffled, so there is nothing to choose
    // between: every level draws a card at random.
    Action aiAction(int seat, int, tabletop::Rng& rng) const override {
        const auto legal = legalActions(seat);
        if (legal.empty()) return {};
        return legal[static_cast<size_t>(rng.below(static_cast<int>(legal.size())))];
    }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc;
        const int n = seats();
        const bool seated = viewer >= 0 && viewer < n;
        std::vector<int> counts(static_cast<size_t>(n));
        std::vector<std::string> line2(static_cast<size_t>(n));
        for (int s = 0; s < n; ++s) {
            const int k = static_cast<int>(hands_[static_cast<size_t>(s)].size());
            counts[static_cast<size_t>(s)] = k;
            const auto it = std::find(out_.begin(), out_.end(), s);
            if (s == loser_) line2[static_cast<size_t>(s)] = "Has the " + oddName();
            else if (it != out_.end()) line2[static_cast<size_t>(s)] = "Safe";
            else line2[static_cast<size_t>(s)] = cardCount(k);
        }
        const int g = phase_ == kPlaying ? giver() : -1;
        const bool myTurn = seated && phase_ == kPlaying && viewer == turn_;
        if (myTurn && g >= 0) line2[static_cast<size_t>(g)] += " - draw one";
        addTable(sc, viewer, n, counts, line2, waitingOn());
        // Only the hand to draw from can be clicked.
        for (Zone& z : sc.zones)
            if (z.id >= kZoneOpponent && z.id < kZoneOpponent + kMaxSeats) {
                const bool from = z.id - kZoneOpponent == g;
                for (SceneCard& c : z.cards) c.dim = myTurn && !from;
            }

        Zone pairs;
        pairs.id = kZonePairs;
        pairs.lay = Lay::Row;
        pairs.x = kScreenW / 2 - kCardW - 3;
        pairs.y = 270;
        pairs.showEmpty = true;
        pairs.label = "Pairs put down: " + std::to_string(pairCount_);
        for (Card c : lastPair_) pairs.cards.push_back(SceneCard{c, true});
        sc.zones.push_back(pairs);

        if (seated) {
            // Sorted by rank for the viewer only: the order it is held in (and
            // offered face down to the next player) stays as it is. Nobody
            // clicks their own hand, so the shown order needs no mapping back.
            std::vector<Card> shown = sortedHand(hands_[static_cast<size_t>(viewer)]);
            std::stable_sort(shown.begin(), shown.end(), [](Card a, Card b) { return rankOf(a) < rankOf(b); });
            Zone h = handZone(shown, nullptr, sel);
            for (size_t i = 0; i < shown.size(); ++i) h.cards[i].glow = shown[i] == lastDrawn_ && lastDrawer_ == viewer;
            sc.zones.push_back(h);
        }

        if (phase_ == kOver) sc.prompt = resultText();
        else if (myTurn) sc.prompt = "Your turn: click one of " + seatName(g) + "'s cards to draw it.";
        else sc.prompt = seatName(turn_) + " draws from " + seatName(g) + ".";

        sc.sidebar.push_back(gameName() + ": " + (oddCard() != kNoCard ? cardName(oddCard()) : "the odd " + rankWordOdd()));
        sc.sidebar.push_back(std::string("Pairs: ") + (colourPairs() ? "same rank and colour" : "same rank"));
        sc.sidebar.push_back(std::string("Its holder ") + (holderWins() ? "wins" : "loses"));
        sc.sidebar.push_back("Pairs down: " + std::to_string(pairCount_));
        // Who is safe is on their name plates.
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer < 0 || viewer >= seats() || phase_ != kPlaying || viewer != turn_) return r;
        const int g = giver();
        if (p.kind == Pick::CardPick && p.zone == kZoneOpponent + g) {
            const Action a{kDraw, viewer, {p.index}};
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
        const int me = a.seat, g = giver();
        auto& from = hands_[static_cast<size_t>(g)];
        auto& mine = hands_[static_cast<size_t>(me)];
        const Card c = from[static_cast<size_t>(a.args[0])];
        from.erase(from.begin() + a.args[0]);
        // The new card goes in at a random place, so nobody can follow it.
        mine.insert(mine.begin() + rng_.below(static_cast<int>(mine.size()) + 1), c);
        knownBy_[static_cast<size_t>(c)] = g;
        lastDrawn_ = c;
        lastDrawer_ = me;
        say(seatName(me) + " draws a card from " + seatName(g) + ".");
        say("You draw the " + cardName(c) + ".", me);
        say(seatName(me) + " takes your " + cardName(c) + ".", g);
        discardPairs(me, false);
        if (from.empty()) goOut(g);
        if (mine.empty()) goOut(me);
        if (holders() <= 1) {
            finish();
            return;
        }
        nextTurn();
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // Every card in another hand, except those `seat` gave that player
        // (it knows where they went), could be anywhere among those hands.
        std::vector<Card*> slots;
        for (int s = 0; s < seats(); ++s) {
            if (s == seat) continue;
            for (Card& c : hands_[static_cast<size_t>(s)])
                if (knownBy_[static_cast<size_t>(c)] != seat) slots.push_back(&c);
        }
        shuffleSlots(slots, rng);
        // Nor does it know the order the others hold their cards in.
        for (int s = 0; s < seats(); ++s)
            if (s != seat) rng.shuffle(hands_[static_cast<size_t>(s)]);
        if (lastDrawer_ != seat) lastDrawn_ = kNoCard;
    }

private:
    std::vector<std::vector<Card>> hands_; // in the order they are offered
    std::vector<int> knownBy_;             // per card: the seat that gave it to its holder (-1: nobody)
    std::vector<int> out_;                 // seats that are safe, in order

public:
    bool seatOut(int s) const override { return std::find(out_.begin(), out_.end(), s) != out_.end(); }

private:
    std::vector<Card> lastPair_;
    int pairCount_ = 0;
    Card lastDrawn_ = kNoCard;
    int lastDrawer_ = -1;
    Phase phase_ = kPlaying;
    int turn_ = 0;
    int loser_ = -1;

    bool jack() const { return setup_.opt(kOptOdd) == 1; }
    bool colourPairs() const { return setup_.opt(kOptPairs) == 1; }
    bool holderWins() const { return setup_.opt(kOptResult) == 1; }
    int oddRank() const { return jack() ? kJack : kQueen; }
    Card removedCard() const { return makeCard(kClubs, oddRank()); }
    // The card that can't be paired, when the rules fix it (pairs by colour).
    Card oddCard() const { return colourPairs() ? makeCard(kSpades, oddRank()) : kNoCard; }
    std::string oddName() const { return jack() ? "Black Peter" : "Old Maid"; }
    std::string gameName() const { return jack() ? "Black Peter" : "Old Maid"; }
    std::string rankWordOdd() const { return jack() ? "Jack" : "Queen"; }

    void reset() {
        hands_.assign(static_cast<size_t>(seats()), {});
        knownBy_.assign(52, -1);
        out_.clear();
        phase_ = kPlaying;
    }

    static bool pairs(Card a, Card b, bool colour) { return rankOf(a) == rankOf(b) && (!colour || isRed(a) == isRed(b)); }

    // The odd card in a hand, if it holds it (pairs by rank: once every other
    // card of the rank is gone, its last card).
    Card oddCardIn(int s) const {
        if (oddCard() != kNoCard) return hasCard(hands_[static_cast<size_t>(s)], oddCard()) ? oddCard() : kNoCard;
        int seen = 0;
        Card mine = kNoCard;
        for (int k = 0; k < seats(); ++k)
            for (Card c : hands_[static_cast<size_t>(k)])
                if (rankOf(c) == oddRank()) {
                    ++seen;
                    if (k == s) mine = c;
                }
        return seen == 1 ? mine : kNoCard;
    }
    bool hasOdd(int s) const { return oddCardIn(s) != kNoCard; }

    void discardPairs(int s, bool deal) {
        auto& h = hands_[static_cast<size_t>(s)];
        std::vector<Card> put;
        bool again = true;
        while (again) {
            again = false;
            for (size_t i = 0; i < h.size() && !again; ++i)
                for (size_t j = i + 1; j < h.size() && !again; ++j)
                    if (pairs(h[i], h[j], colourPairs())) {
                        const Card a = h[i], b = h[j];
                        put.push_back(a);
                        put.push_back(b);
                        h.erase(h.begin() + static_cast<long>(j));
                        h.erase(h.begin() + static_cast<long>(i));
                        lastPair_ = {a, b};
                        ++pairCount_;
                        again = true;
                    }
        }
        if (put.empty()) {
            if (deal) say(seatName(s) + " has no pairs.");
            return;
        }
        if (deal) {
            const int k = static_cast<int>(put.size() / 2);
            say(seatName(s) + " puts down " + std::to_string(k) + (k == 1 ? " pair: " : " pairs: ") + listCards(put) + ".");
        } else {
            say(seatName(s) + " pairs the " + listCards(put) + ".");
        }
    }

    void goOut(int s) {
        if (std::find(out_.begin(), out_.end(), s) != out_.end()) return;
        out_.push_back(s);
        say(seatName(s) + " has no cards left and is safe.");
    }

    int holders() const {
        int k = 0;
        for (const auto& h : hands_) k += !h.empty();
        return k;
    }

    // The nearest seat before s (to its right) that holds cards, not s itself.
    int previousHolder(int s) const {
        const int n = seats();
        for (int i = 1; i < n; ++i) {
            const int t = ((s - i) % n + n) % n;
            if (!hands_[static_cast<size_t>(t)].empty()) return t;
        }
        return -1;
    }
    int giver() const { return previousHolder(turn_); }

    // The next seat after the current one that holds cards draws.
    void nextTurn() {
        const int n = seats();
        for (int i = 1; i <= n; ++i) {
            const int t = (turn_ + i) % n;
            if (!hands_[static_cast<size_t>(t)].empty()) {
                turn_ = t;
                return;
            }
        }
    }

    void finish() {
        phase_ = kOver;
        for (int s = 0; s < seats(); ++s)
            if (!hands_[static_cast<size_t>(s)].empty()) loser_ = s;
        if (loser_ < 0) loser_ = out_.empty() ? 0 : out_.back(); // not possible with a real deal
        const auto& h = hands_[static_cast<size_t>(loser_)];
        const std::string card = h.empty() ? oddName() : cardName(h[0]);
        say(seatName(loser_) + " is left holding the " + card + ".");
        say(resultText());
        std::ostringstream sum;
        sum << "Game over\n\n" << seatName(loser_) << " is left with the " << card << ", the " << oddName() << ".\n\n";
        if (!holderWins()) {
            sum << "Safe, in the order they went out:\n";
            for (int s : out_)
                if (s != loser_) sum << "  " << seatName(s) << "\n";
        }
        sum << "\n" << resultText();
        pause(sum.str());
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<OldMaid>(s); }

} // namespace

namespace family {
std::unique_ptr<Match> oldMaidAt(const Setup& s, const Position& p) { return std::make_unique<OldMaid>(s, p); }
} // namespace family

const GameInfo& oldMaidInfo() {
    static const GameInfo info{
        "oldmaid",
        "Old Maid",
        "Family games",
        "Pair your cards and don't be left with the Old Maid.",
        3,
        6,
        4,
        false,
        {
            {"oddcard", "The odd card", "Which card is taken out of the pack, leaving its partner unpaired.",
             {"A Queen (Old Maid)", "A Jack (Black Peter)"}, 0},
            {"pairs", "Pairs", "Which two cards make a pair.",
             {"Any two of the same rank", "Same rank and same colour"}, 0},
            {"result", "The odd card's holder", "Whether being left with the odd card loses (as usual) or wins.",
             {"Loses", "Wins"}, 0},
        },
        &create,
        2,
    };
    return info;
}

} // namespace ct
