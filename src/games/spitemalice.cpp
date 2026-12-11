// Spite and Malice (docs/rules/spitemalice.md): two players race to empty
// their pay-off piles onto shared centre stacks built from Ace to Queen,
// Kings wild; each turn ends with a card on one of your four discard piles.
#include <algorithm>
#include <sstream>

#include "cards/table.hpp"
#include "families/beatlay/beatlay.hpp"
#include "families/shedding/shedding.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using shedding::listCards;

enum Opt { kOptPayoff, kOptCentre, kOptStockOut };
enum ActType { kPlay = 0, kDiscard = 1 };
enum From { kFromHand = 0, kFromPayoff = 1, kFromDiscard = 2 }; // + pile (0..3)
enum Phase { kPlaying, kOver };
enum ZoneId {
    kZoneStock = 1,
    kZonePayoff = 10,   // + seat
    kZoneMyPile = 20,   // + pile: the viewer's discard piles
    kZoneTheirPile = 30, // + pile: the opponent's
    kZoneStack = 40,    // + centre stack (one past the last: a new stack)
};

constexpr int kHand = 5, kPiles = 4, kTop = 12; // a stack is complete at the Queen
constexpr int kTurnLimit = 400;                 // turns, then the game ends as if the stock ran out
constexpr int kNormalNodes = 25, kExpertNodes = 600; // look-ahead budgets (plays this turn)
constexpr int kExpertSpite = 60;

// A card's value on a centre stack: Ace 1 ... Queen 12; Kings are wild.
int val(Card c) { return lowRank(c); }
bool isKing(Card c) { return rankOf(c) == kKing; }

class SpiteMalice : public Match {
public:
    explicit SpiteMalice(const Setup& s) : Match(s) { deal(); }
    SpiteMalice(const Setup& s, const beatlay::SpitePosition& p) : Match(s) {
        hands_ = p.hands;
        hands_.resize(2);
        payoff_ = p.payoff;
        payoff_.resize(2);
        piles_ = p.discards;
        piles_.resize(2);
        for (auto& ps : piles_) ps.resize(kPiles);
        stacks_ = p.centre;
        stock_ = p.stock;
        turn_ = p.turn;
        phase_ = kPlaying;
        turns_ = 1;
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<SpiteMalice>(*this); }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        if (phase_ == kPlaying) return {turn_};
        return {};
    }

    bool isLegal(const Action& a) const override {
        if (phase_ != kPlaying || a.seat != turn_) return false;
        if (a.type == kDiscard)
            return a.args.size() == 2 && hasCard(hand(a.seat), a.args[0]) && a.args[1] >= 0 && a.args[1] < kPiles;
        if (a.type != kPlay || a.args.size() != 3) return false;
        const Card c = a.args[0];
        const bool have = a.args[1] == kFromHand ? hasCard(hand(a.seat), c) : c != kNoCard && source(a.seat, a.args[1]) == c;
        return have && fits(c, a.args[2]);
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (phase_ != kPlaying || seat != turn_) return v;
        const auto shown = shownHand(seat);
        const int stacks = static_cast<int>(stacks_.size());
        auto plays = [&](Card c, int from) {
            for (int j = 0; j <= stacks; ++j)
                if (fits(c, j)) v.push_back({kPlay, seat, {c, from, j}});
        };
        if (!payoff_[static_cast<size_t>(seat)].empty()) plays(payoff_[static_cast<size_t>(seat)].back(), kFromPayoff);
        for (int i = 0; i < kPiles; ++i)
            if (!pile(seat, i).empty()) plays(pile(seat, i).back(), kFromDiscard + i);
        std::vector<Card> seen;
        for (Card c : shown) {
            if (hasCard(seen, c)) continue; // two packs: the same card twice is one choice
            seen.push_back(c);
            plays(c, kFromHand);
        }
        for (Card c : seen)
            for (int i = 0; i < kPiles; ++i) v.push_back({kDiscard, seat, {c, i}});
        return v;
    }

    std::vector<int> standings() const override {
        std::vector<int> o{0, 1};
        if (winner_ == 1 || (winner_ < 0 && payoff_[1].size() < payoff_[0].size())) o = {1, 0};
        return o;
    }

    std::vector<int> winners() const override {
        if (winner_ >= 0) return {winner_};
        if (payoff_[0].size() == payoff_[1].size() || !fewerWins()) return standings(); // a draw: both
        return {standings()[0]};
    }

    std::string resultText() const override {
        if (winner_ >= 0) {
            const int left = static_cast<int>(payoff_[static_cast<size_t>(1 - winner_)].size());
            return seatName(winner_) + " wins, with " + std::to_string(left) + (left == 1 ? " card" : " cards") + " left on " +
                   seatName(1 - winner_) + "'s pay-off pile!";
        }
        const size_t a = payoff_[0].size(), b = payoff_[1].size();
        const std::string why = stopped_ ? "the game went on too long" : "the stock ran out";
        if (!fewerWins() || a == b) return "A draw: " + why + ".";
        const int w = a < b ? 0 : 1;
        return std::string(stopped_ ? "The game went on too long: " : "The stock ran out: ") + seatName(w) +
               " wins with fewer pay-off cards left.";
    }

    std::string resultScore(int s) const override {
        return countOf(static_cast<long long>(payoff_[static_cast<size_t>(s)].size()), "pay-off card") + " left";
    }

    // A draw puts both first, whatever their pay-off counts.
    std::vector<ResultLine> resultLines() const override {
        auto v = Match::resultLines();
        if (winners().size() == 2)
            for (ResultLine& l : v) l.place = 1;
        return v;
    }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int me = viewer < 0 ? 0 : viewer;
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Spite and Malice. The aim is to be first to get rid of your pay-off pile. Suits "
                     "don't matter, only ranks: Ace low up to Queen, and Kings are wild.",
                     kPointNothing});
        t.push_back({"This is your pay-off pile. Only its top card is face up. Play it to the centre whenever you "
                     "can: each card played turns up the next.",
                     kZonePayoff + me});
        t.push_back({"The centre stacks are shared. A stack must start with an Ace, then 2, 3 and so on up to the "
                     "Queen. A King can stand for any card but the Ace. " + centreText() +
                         " A finished stack is shuffled back into the stock.",
                     kZoneStack});
        t.push_back({"These are your four discard piles. Every turn ends with a card from your hand on one of them. "
                     "Only their top cards can be played to the centre later, so think about the order.",
                     kZoneMyPile});
        t.push_back({"Your hand. At the start of each turn you draw up to five cards; if you play all five to the "
                     "centre, you draw five more and go on.",
                     kZoneHand});
        t.push_back({"Your opponent's pay-off pile. Watch its top card: try not to leave a stack where it can be "
                     "played next.",
                     kZonePayoff + (1 - me)});
        t.push_back({"The stock you draw from. If it runs out, the game ends.", kZoneStock});
        t.push_back({"Every move is written here, newest at the bottom.", kPointLog});
        t.push_back({"Click a card (in your hand, the top of your pay-off pile or of a discard pile), then the "
                     "centre stack to play it on - or, for a hand card, one of your discard piles to end your turn. "
                     "This line always says what to do now.",
                     kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        if (seat != turn_) return "Waiting for " + seatName(turn_) + ".";
        const auto& po = payoff_[static_cast<size_t>(seat)];
        std::string t;
        if (!po.empty()) {
            const Card top = po.back();
            bool now = false;
            for (int j = 0; j <= static_cast<int>(stacks_.size()); ++j) now = now || fits(top, j);
            t = "Your pay-off card is the " + cardName(top) + ". ";
            if (now) t += "It can be played to the centre right now - do it: click it, then the stack. ";
            else if (isKing(top)) t += "A King can't start a stack; it goes on any stack once one is started. ";
            else if (val(top) == 1) t += "An Ace starts a new stack, but there is no room for another stack until one is finished. ";
            else t += "To play it, a stack must reach " + shedding::rankWord(val(top) - 1 == 1 ? kAce : val(top) - 1) +
                      " first: build up to it from your hand and discard tops, using Kings if you must. ";
        }
        std::string need;
        for (size_t j = 0; j < stacks_.size(); ++j)
            need += (j ? ", " : "") + std::string(shedding::rankWord(need_(static_cast<int>(j)) == 1 ? kAce : need_(static_cast<int>(j))));
        t += stacks_.empty() ? "No stack is started: only an Ace can start one. "
                             : "The centre stacks need: " + need + ". ";
        t += "When you can't (or don't want to) play more, put a hand card on one of your discard piles to end your "
             "turn: high cards are best kept low on the piles, with lower ones on top in order.";
        return t;
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        if (phase_ != kPlaying) return {};
        if (level <= 1) return beginnerAction(seat, rng);
        return planAction(seat, level >= 3 ? kExpertNodes : kNormalNodes);
    }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc;
        const bool seated = viewer == 0 || viewer == 1;
        const int me = seated ? viewer : 0, them = 1 - me;
        std::vector<int> counts{static_cast<int>(hand(0).size()), static_cast<int>(hand(1).size())};
        std::vector<std::string> line2(2);
        for (int s = 0; s < 2; ++s)
            line2[static_cast<size_t>(s)] = "Pay-off " + std::to_string(payoff_[static_cast<size_t>(s)].size()) +
                                            "   Hand " + std::to_string(hand(s).size());
        addTable(sc, viewer, 2, counts, line2, waitingOn());

        const bool myTurn = seated && phase_ == kPlaying && viewer == turn_;
        const Pick src = sel.empty() ? Pick{} : sel[0];
        const Card chosen = myTurn ? selectedCard(viewer, sel) : kNoCard;

        auto payoffZone = [&](int s, float x, float y, float scale) {
            Zone z;
            z.id = kZonePayoff + s;
            z.lay = Lay::Pile;
            z.x = x;
            z.y = y;
            z.scale = scale;
            z.showEmpty = true;
            const auto& po = payoff_[static_cast<size_t>(s)];
            if (!po.empty()) {
                SceneCard c{po.back(), true};
                c.glow = po.back() == lastCard_ && s == lastSeat_ && lastFrom_ == kFromPayoff;
                if (s == viewer && myTurn) {
                    c.dim = !playable(po.back());
                    c.sel = src.zone == z.id;
                }
                z.cards.push_back(c);
            }
            z.count = static_cast<int>(po.size());
            z.label = s == me && seated ? "Your pay-off" : seatName(s) + "'s pay-off";
            sc.zones.push_back(z);
        };
        auto pileZones = [&](int s, int base, float x, float y, float scale, float h) {
            for (int i = 0; i < kPiles; ++i) {
                Zone z;
                z.id = base + i;
                z.lay = Lay::Column;
                z.x = x + static_cast<float>(i) * (kCardW * scale + 12);
                z.y = y;
                z.h = h;
                z.scale = scale;
                z.showEmpty = true;
                // The first pile names the four, so they aren't taken for centre stacks.
                if (i == 0) z.label = s == me && seated ? "Your discards" : seatName(s) + "'s discards";
                const auto& p = pile(s, i);
                // The top 12 at most: a longer pile can't be squeezed into
                // its space and would run into the row below (the cards under
                // the top one are dimmed anyway).
                for (size_t k = p.size() > 12 ? p.size() - 12 : 0; k < p.size(); ++k) {
                    SceneCard c{p[k], true};
                    const bool top = k + 1 == p.size();
                    if (s == viewer && myTurn) {
                        c.dim = !top || !playable(p[k]);
                        c.sel = top && src.zone == z.id;
                    } else {
                        c.dim = !top;
                    }
                    z.cards.push_back(c);
                }
                // Clicking an empty pile of your own discards the chosen hand card there.
                z.target = s == viewer && myTurn && src.zone == kZoneHand && chosen != kNoCard;
                sc.zones.push_back(z);
            }
        };
        // The opponent's row, its labels clear of the header bar.
        payoffZone(them, 300, 62, 0.75f);
        pileZones(them, kZoneTheirPile, 790, 62, 0.75f, 128);

        // The middle row (stock, then the centre stacks) centred on the
        // table, sized for the stacks there may be so it doesn't jump about.
        const int maxSt = maxStacks();
        const int shownStacks = static_cast<int>(stacks_.size()) + (static_cast<int>(stacks_.size()) < maxSt ? 1 : 0);
        const int widthStacks = std::max(shownStacks, std::min(maxSt, 4));
        const float rowW = 140 + 88 * static_cast<float>(widthStacks - 1) + kCardW;
        const float midX = std::max(24.0f, kScreenW / 2 - rowW / 2);

        Zone stock;
        stock.id = kZoneStock;
        stock.lay = Lay::Pile;
        stock.x = midX;
        stock.y = 220;
        stock.showEmpty = true;
        if (!stock_.empty()) stock.cards.push_back(SceneCard{kNoCard, false});
        stock.count = static_cast<int>(stock_.size());
        stock.label = "Stock";
        sc.zones.push_back(stock);

        for (int j = 0; j < shownStacks; ++j) {
            Zone z;
            z.id = kZoneStack + j;
            z.lay = Lay::Pile;
            z.x = midX + 140 + static_cast<float>(j) * 88;
            z.y = 220;
            z.showEmpty = true;
            z.target = myTurn && chosen != kNoCard && fits(chosen, j);
            if (j < static_cast<int>(stacks_.size())) {
                const auto& st = stacks_[static_cast<size_t>(j)];
                SceneCard c{st.back(), true};
                c.glow = j == lastStack_ && lastCard_ == st.back();
                z.cards.push_back(c);
                z.count = static_cast<int>(st.size());
                const int at = static_cast<int>(st.size());
                z.label = isKing(st.back()) ? "King as " + shedding::rankWord(at == 1 ? kAce : at) : "Up to " + shedding::rankWord(at == 1 ? kAce : at);
            } else {
                z.label = "New stack";
            }
            sc.zones.push_back(z);
        }

        // The person's row centred: the pay-off, then the four discard piles.
        const float myW = 140 + 3 * (kCardW * 0.8f + 12) + kCardW * 0.8f;
        payoffZone(me, kScreenW / 2 - myW / 2, 370, 1.0f);
        pileZones(me, kZoneMyPile, kScreenW / 2 - myW / 2 + 140, 370, 0.8f, 128);

        if (seated) {
            const auto shown = shownHand(viewer);
            Zone h = handZone(shown, {}, src.zone == kZoneHand ? sel : std::vector<Pick>{});
            // On your turn, the hand cards that can go to a centre stack now.
            if (myTurn)
                for (SceneCard& c : h.cards) c.glow = !c.sel && playable(c.card);
            sc.zones.push_back(h);
        }

        if (phase_ == kPlaying) {
            if (myTurn) {
                if (chosen == kNoCard) sc.prompt = "Choose a card to play to the centre, or a hand card to discard.";
                else if (src.zone == kZoneHand) sc.prompt = "Now click a centre stack for the " + cardName(chosen) + ", or one of your discard piles to end your turn.";
                else sc.prompt = "Now click a centre stack for the " + cardName(chosen) + ".";
            } else {
                sc.prompt = "Waiting for " + seatName(turn_) + ".";
            }
        } else {
            sc.prompt = resultText();
        }

        sc.sidebar.push_back("Stock: " + std::to_string(stock_.size()) + (stock_.size() == 1 ? " card" : " cards"));
        sc.sidebar.push_back("Centre stacks: " + std::to_string(stacks_.size()) +
                             (maxSt < 99 ? " of " + std::to_string(maxSt) : ""));
        sc.sidebar.push_back("Ace to Queen; Kings wild");
        sc.sidebar.push_back("Pay-off piles of " + std::to_string(payoffSize()));
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer < 0 || viewer > 1 || phase_ != kPlaying || viewer != turn_) return r;
        auto act = [&](const Action& a) {
            if (isLegal(a)) {
                r.act = true;
                r.action = a;
                sel.clear();
            }
        };
        const Card chosen = selectedCard(viewer, sel);
        const int from = sel.empty() ? -1 : fromOf(sel[0]);
        if (p.kind == Pick::ButtonPick) return r;
        // A centre stack: play the chosen card there.
        if (p.zone >= kZoneStack && p.zone < kZoneStack + 20) {
            if (chosen != kNoCard) act({kPlay, viewer, {chosen, from, p.zone - kZoneStack}});
            return r;
        }
        const auto shown = shownHand(viewer);
        auto choose = [&](const Pick& q) {
            const bool same = !sel.empty() && sel[0].zone == q.zone && sel[0].index == q.index;
            sel.clear();
            if (!same) sel.push_back(q);
        };
        if (p.zone == kZoneHand && p.kind == Pick::CardPick && p.index >= 0 && p.index < static_cast<int>(shown.size())) {
            choose(p);
            return r;
        }
        if (p.zone == kZonePayoff + viewer && !payoff_[static_cast<size_t>(viewer)].empty()) {
            choose({Pick::CardPick, p.zone, 0, -1});
            return r;
        }
        if (p.zone >= kZoneMyPile && p.zone < kZoneMyPile + kPiles) {
            const int i = p.zone - kZoneMyPile;
            if (from == kFromHand && chosen != kNoCard) {
                act({kDiscard, viewer, {chosen, i}});
                return r;
            }
            if (!pile(viewer, i).empty()) choose({Pick::CardPick, p.zone, 0, -1});
        }
        return r;
    }

protected:
    void doApply(const Action& a) override {
        const int s = a.seat;
        if (a.type == kDiscard) {
            const Card c = a.args[0];
            removeCards(hands_[static_cast<size_t>(s)], {c});
            piles_[static_cast<size_t>(s)][static_cast<size_t>(a.args[1])].push_back(c);
            lastCard_ = kNoCard;
            note(seatName(s) + " discards the " + cardName(c) + " on pile " + std::to_string(a.args[1] + 1) + ".");
            turn_ = 1 - s;
            ++turns_;
            if (turns_ > kTurnLimit) {
                stopped_ = true;
                stockOut();
                return;
            }
            startTurn();
            return;
        }
        const Card c = a.args[0];
        const int from = a.args[1], j = a.args[2];
        if (from == kFromHand) removeCards(hands_[static_cast<size_t>(s)], {c});
        else if (from == kFromPayoff) payoff_[static_cast<size_t>(s)].pop_back();
        else piles_[static_cast<size_t>(s)][static_cast<size_t>(from - kFromDiscard)].pop_back();
        if (j == static_cast<int>(stacks_.size())) stacks_.push_back({});
        auto& st = stacks_[static_cast<size_t>(j)];
        st.push_back(c);
        const int at = static_cast<int>(st.size());
        lastCard_ = c;
        lastStack_ = j;
        lastSeat_ = s;
        lastFrom_ = from;
        const std::string where = from == kFromHand ? "" : from == kFromPayoff ? " from the pay-off pile" : " from discard pile " + std::to_string(from - kFromDiscard + 1);
        if (at == 1) note(seatName(s) + " starts a new stack with the " + cardName(c) + where + ".");
        else if (isKing(c)) note(seatName(s) + " plays the " + cardName(c) + where + " as " + shedding::rankWord(at) + ".");
        else note(seatName(s) + " plays the " + cardName(c) + where + ".");
        if (from == kFromPayoff) {
            const auto& po = payoff_[static_cast<size_t>(s)];
            if (po.empty()) {
                winner_ = s;
                phase_ = kOver;
                note(seatName(s) + " has played the last pay-off card and wins!");
                endGame();
                return;
            }
            note(seatName(s) + " turns up the " + cardName(po.back()) + " on the pay-off pile.");
        }
        if (at == kTop) {
            for (Card x : st) stock_.push_back(x);
            stacks_.erase(stacks_.begin() + j);
            rng_.shuffle(stock_);
            lastStack_ = -1;
            note("The stack is complete and is shuffled into the stock.");
        }
        if (hand(s).empty()) {
            if (stock_.empty()) {
                stockOut();
                return;
            }
            note(seatName(s) + " has played every card in hand and draws again.");
            drawUp(s);
        }
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // Hidden from everyone: the stock and the pay-off piles under their
        // top cards. Hidden from this seat: the other hand.
        std::vector<Card*> slots;
        for (Card& c : hands_[static_cast<size_t>(1 - seat)]) slots.push_back(&c);
        for (Card& c : stock_) slots.push_back(&c);
        for (auto& po : payoff_)
            for (size_t i = 0; i + 1 < po.size(); ++i) slots.push_back(&po[i]);
        shuffleSlots(slots, rng);
    }

private:
    std::vector<std::vector<Card>> hands_, payoff_, stacks_;
    std::vector<std::vector<std::vector<Card>>> piles_;
    std::vector<Card> stock_;
    Phase phase_ = kPlaying;
    int turn_ = 0, turns_ = 0, winner_ = -1;
    bool stopped_ = false; // ended by the turn limit
    Card lastCard_ = kNoCard;
    int lastStack_ = -1, lastSeat_ = -1, lastFrom_ = -1;
    bool quiet_ = false;

    int payoffSize() const {
        static const int v[] = {20, 26, 30, 15};
        return v[std::clamp(setup_.opt(kOptPayoff), 0, 3)];
    }
    int maxStacks() const {
        const int o = setup_.opt(kOptCentre);
        return o == 0 ? 3 : o == 1 ? 4 : 99;
    }
    std::string centreText() const {
        const int m = maxStacks();
        return m < 99 ? "There may be up to " + std::to_string(m) + " stacks at once." : "There may be any number of stacks.";
    }
    bool fewerWins() const { return setup_.opt(kOptStockOut) == 1; }

    void note(const std::string& t, int seat = -1) {
        if (!quiet_) say(t, seat);
    }

    const std::vector<Card>& hand(int s) const { return hands_[static_cast<size_t>(s)]; }
    const std::vector<Card>& pile(int s, int i) const { return piles_[static_cast<size_t>(s)][static_cast<size_t>(i)]; }
    std::vector<Card> shownHand(int s) const { return sortedHand(hand(s), 1); }

    // The value the next card on stack j must have (1: a new stack).
    int need_(int j) const { return j < static_cast<int>(stacks_.size()) ? static_cast<int>(stacks_[static_cast<size_t>(j)].size()) + 1 : 1; }
    bool fits(Card c, int j) const {
        if (c < 0 || c >= 52 || j < 0) return false;
        const int n = static_cast<int>(stacks_.size());
        if (j > n) return false;
        if (j == n) return n < maxStacks() && val(c) == 1;
        return isKing(c) || val(c) == need_(j);
    }
    bool playable(Card c) const {
        for (int j = 0; j <= static_cast<int>(stacks_.size()); ++j)
            if (fits(c, j)) return true;
        return false;
    }
    // The card a source holds now (kNoCard: none). Hand: any card (checked apart).
    Card source(int seat, int from) const {
        if (from == kFromPayoff) {
            const auto& po = payoff_[static_cast<size_t>(seat)];
            return po.empty() ? kNoCard : po.back();
        }
        if (from >= kFromDiscard && from < kFromDiscard + kPiles) {
            const auto& p = pile(seat, from - kFromDiscard);
            return p.empty() ? kNoCard : p.back();
        }
        return kNoCard;
    }
    int fromOf(const Pick& p) const {
        if (p.zone == kZoneHand) return kFromHand;
        if (p.zone >= kZonePayoff && p.zone < kZonePayoff + 2) return kFromPayoff;
        if (p.zone >= kZoneMyPile && p.zone < kZoneMyPile + kPiles) return kFromDiscard + p.zone - kZoneMyPile;
        return -1;
    }
    Card selectedCard(int viewer, const std::vector<Pick>& sel) const {
        if (sel.empty()) return kNoCard;
        const Pick& p = sel[0];
        if (p.zone == kZoneHand) {
            const auto shown = shownHand(viewer);
            return p.index >= 0 && p.index < static_cast<int>(shown.size()) ? shown[static_cast<size_t>(p.index)] : kNoCard;
        }
        const int f = fromOf(p);
        return f >= kFromPayoff ? source(viewer, f) : kNoCard;
    }

    void deal() {
        std::vector<Card> deck = makeDeck(2);
        rng_.shuffle(deck);
        const int n = payoffSize();
        payoff_.assign(2, {});
        hands_.assign(2, {});
        piles_.assign(2, std::vector<std::vector<Card>>(kPiles));
        size_t k = 0;
        for (int i = 0; i < n; ++i)
            for (int s = 0; s < 2; ++s) payoff_[static_cast<size_t>(s)].push_back(deck[k++]);
        stock_.assign(deck.begin() + static_cast<long>(k), deck.end());
        note("Each player has a pay-off pile of " + std::to_string(n) + " cards.");
        // Who starts: the higher pay-off card (King high); equal: shuffle both and look again.
        auto rank = [](Card c) { return isKing(c) ? 13 : val(c); };
        while (rank(payoff_[0].back()) == rank(payoff_[1].back())) {
            note("Both pay-off piles show a " + shedding::rankWord(rankOf(payoff_[0].back())) + ": both are shuffled again.");
            rng_.shuffle(payoff_[0]);
            rng_.shuffle(payoff_[1]);
        }
        for (int s = 0; s < 2; ++s) note(seatName(s) + " turns up the " + cardName(payoff_[static_cast<size_t>(s)].back()) + ".");
        turn_ = rank(payoff_[0].back()) > rank(payoff_[1].back()) ? 0 : 1;
        note(seatName(turn_) + " has the higher card and plays first.");
        // Five cards each from the stock, the first player first.
        for (int i = 0; i < 2; ++i) drawUp((turn_ + i) % 2, false);
        turns_ = 1;
        phase_ = kPlaying;
    }

    void drawUp(int s, bool announce = true) {
        auto& h = hands_[static_cast<size_t>(s)];
        std::vector<Card> got;
        while (static_cast<int>(h.size()) < kHand && !stock_.empty()) {
            got.push_back(stock_.back());
            h.push_back(stock_.back());
            stock_.pop_back();
        }
        if (got.empty()) return;
        if (announce) note(seatName(s) + " draws " + (got.size() == 1 ? "a card." : std::to_string(got.size()) + " cards."));
        note("You draw " + listCards(got) + ".", s);
    }

    void startTurn() {
        const int s = turn_;
        if (static_cast<int>(hand(s).size()) < kHand && stock_.empty()) {
            stockOut();
            return;
        }
        drawUp(s);
    }

    void stockOut() {
        phase_ = kOver;
        note(stopped_ ? "The game has gone on too long and is stopped." : "The stock has run out.");
        note(resultText());
        endGame();
    }

    void endGame() {
        if (quiet_) return;
        std::ostringstream sum;
        sum << "Game over\n\n";
        for (int s = 0; s < 2; ++s)
            sum << seatName(s) << ": " << countOf(static_cast<long long>(payoff_[static_cast<size_t>(s)].size()), "pay-off card")
                << " left\n";
        sum << "\n" << resultText();
        pause(sum.str());
    }

    // ---- Computer players -----------------------------------------------------

    Action beginnerAction(int seat, tabletop::Rng& rng) const {
        const auto legal = legalActions(seat);
        std::vector<Action> plays, discards;
        for (const Action& a : legal) {
            if (a.type == kPlay && a.args[1] == kFromPayoff && rng.below(5) != 0) return a;
            (a.type == kPlay ? plays : discards).push_back(a);
        }
        if (!plays.empty() && rng.below(3) != 0) return plays[static_cast<size_t>(rng.below(static_cast<int>(plays.size())))];
        return discards[static_cast<size_t>(rng.below(static_cast<int>(discards.size())))];
    }

    // A light copy of one turn for the computer players' look-ahead.
    struct Turn {
        std::vector<Card> hand;
        std::vector<std::vector<Card>> piles;
        std::vector<int> stacks; // the value on top of each stack
        Card payoff = kNoCard;
        int spite = 60;    // how much leaving the opponent a pay-off play costs
        bool deep = false; // the Expert: counts the opponent's discard tops too
        int payoffPlayed = 0, fromPiles = 0, fromHand = 0, kingsUsed = 0;
        bool drawn = false; // emptied the hand: draws five more (the look-ahead stops)
    };

    Turn turnNow(int seat) const {
        Turn t;
        t.hand = hand(seat);
        t.piles = piles_[static_cast<size_t>(seat)];
        for (const auto& st : stacks_) t.stacks.push_back(static_cast<int>(st.size()));
        t.payoff = payoff_[static_cast<size_t>(seat)].empty() ? kNoCard : payoff_[static_cast<size_t>(seat)].back();
        return t;
    }
    bool fitsT(const Turn& t, Card c, int j) const {
        const int n = static_cast<int>(t.stacks.size());
        if (j == n) return n < maxStacks() && val(c) == 1;
        return isKing(c) || val(c) == t.stacks[static_cast<size_t>(j)] + 1;
    }
    // A move in the look-ahead: the action, and the turn after it.
    void moves(const Turn& t, int seat, std::vector<std::pair<Action, Turn>>& out) const {
        const int n = static_cast<int>(t.stacks.size());
        auto add = [&](Card c, int from, int j) {
            Turn u = t;
            if (from == kFromHand) removeCards(u.hand, {c}), ++u.fromHand;
            else if (from == kFromPayoff) u.payoff = kNoCard, ++u.payoffPlayed;
            else u.piles[static_cast<size_t>(from - kFromDiscard)].pop_back(), ++u.fromPiles;
            if (isKing(c)) ++u.kingsUsed;
            if (j == n) u.stacks.push_back(1);
            else ++u.stacks[static_cast<size_t>(j)];
            if (u.stacks[static_cast<size_t>(j)] == kTop) u.stacks.erase(u.stacks.begin() + j);
            if (u.hand.empty()) u.drawn = true;
            out.push_back({Action{kPlay, seat, {c, from, j}}, u});
        };
        auto tryCard = [&](Card c, int from) {
            // Stacks needing the same value are one choice.
            std::vector<int> seen;
            for (int j = 0; j <= n; ++j) {
                if (!fitsT(t, c, j)) continue;
                const int key = j == n ? 0 : t.stacks[static_cast<size_t>(j)];
                if (std::find(seen.begin(), seen.end(), key) != seen.end()) continue;
                seen.push_back(key);
                add(c, from, j);
            }
        };
        if (t.payoff != kNoCard) tryCard(t.payoff, kFromPayoff);
        for (int i = 0; i < kPiles; ++i)
            if (!t.piles[static_cast<size_t>(i)].empty()) tryCard(t.piles[static_cast<size_t>(i)].back(), kFromDiscard + i);
        std::vector<int> ranks;
        for (Card c : t.hand) {
            if (std::find(ranks.begin(), ranks.end(), rankOf(c)) != ranks.end()) continue;
            ranks.push_back(rankOf(c));
            tryCard(c, kFromHand);
        }
    }

    // The value a stack needing `needV` would need after `seat` plays on it
    // all it can from the tops of its discard piles, stopping at `goal`.
    int reach(int seat, int needV, int goal) const {
        std::vector<std::vector<Card>> ps = piles_[static_cast<size_t>(seat)];
        bool moved = true;
        while (moved && needV < goal && needV <= kTop) {
            moved = false;
            for (auto& p : ps)
                if (!p.empty() && !isKing(p.back()) && val(p.back()) == needV) {
                    p.pop_back();
                    ++needV;
                    moved = true;
                    break;
                }
        }
        return needV;
    }

    // How good a turn's end is for `seat`, the opponent's pay-off top in mind.
    int score(const Turn& t, int seat) const {
        int v = t.payoffPlayed * 1000 + t.fromPiles * 10 + t.fromHand * 8 - t.kingsUsed * 15;
        for (Card c : t.hand) v += isKing(c) ? 10 : -14; // cards kept mean fewer drawn next turn
        const auto& op = payoff_[static_cast<size_t>(1 - seat)];
        if (!op.empty()) {
            const Card o = op.back();
            const int n = static_cast<int>(t.stacks.size());
            bool helps = false, near = false;
            for (int j = 0; j < n; ++j) {
                int needV = t.stacks[static_cast<size_t>(j)] + 1;
                // The Expert also sees how far the opponent's own discard tops
                // (all face up) would carry the stack towards their card.
                if (t.deep && !isKing(o) && val(o) > needV) needV = reach(1 - seat, needV, val(o));
                if (isKing(o) || needV == val(o)) helps = true;
                if (!isKing(o) && val(o) > needV && val(o) - needV <= 2) near = true;
            }
            if (val(o) == 1 && !isKing(o) && n < maxStacks()) helps = true;
            v -= helps ? t.spite : near ? t.spite / 6 : 0;
        }
        // Our own pay-off card: better when a stack is close below it.
        if (t.payoff != kNoCard && !isKing(t.payoff)) {
            int best = 99;
            for (int s : t.stacks)
                if (val(t.payoff) > s) best = std::min(best, val(t.payoff) - s - 1);
            if (best < 99) v += std::max(0, 30 - best * 8);
        }
        if (t.drawn) v += 100; // five fresh cards
        return v;
    }
    // The best card to discard and where, and the value of the turn ending so.
    std::pair<Action, int> bestDiscard(const Turn& t, int seat) const {
        Action best{kDiscard, seat, {}};
        int bestV = -(1 << 30);
        const int base = score(t, seat);
        for (Card c : t.hand) {
            for (int i = 0; i < kPiles; ++i) {
                const auto& p = t.piles[static_cast<size_t>(i)];
                int v = base - (isKing(c) ? 60 : 0) + val(c) * 2;
                if (p.empty()) v += 4;
                else {
                    const Card top = p.back();
                    if (isKing(top)) v -= 6;
                    else if (val(top) == val(c) + 1) v += 22; // building down
                    else if (val(top) == val(c)) v += 16;
                    else if (val(top) < val(c)) v -= 12 + (val(c) - val(top)); // buries a lower card
                    else v -= (val(top) - val(c));
                }
                // Empty piles are worth keeping for a while.
                int empties = 0;
                for (const auto& q : t.piles) empties += q.empty();
                if (p.empty() && empties > 1) v += 2;
                if (v > bestV || (v == bestV && (best.args.empty() || c < best.args[0]))) bestV = v, best = {kDiscard, seat, {c, i}};
            }
        }
        return {best, bestV};
    }

    // A search through the sequences of plays open this turn (as far as the
    // budget goes), each ending with the best discard: Normal looks a few
    // plays ahead, the Expert much further.
    Action planAction(int seat, int budget) const {
        Turn t = turnNow(seat);
        if (budget >= kExpertNodes) t.spite = kExpertSpite, t.deep = true;
        int nodes = 0;
        Action first{};
        search(t, seat, budget, nodes, first);
        if (first.args.empty()) return bestDiscard(t, seat).first;
        return first;
    }

    int search(const Turn& t, int seat, int budget, int& nodes, Action& first) const {
        ++nodes;
        auto stop = bestDiscard(t, seat);
        int bestV = t.drawn ? score(t, seat) : stop.second;
        first = t.drawn ? Action{} : stop.first;
        if (t.drawn || t.payoffPlayed > 0) {
            // A new pay-off card (or a new hand) is turned up: think again then.
            if (t.payoffPlayed > 0) bestV = score(t, seat) + 200;
            return bestV;
        }
        std::vector<std::pair<Action, Turn>> ms;
        moves(t, seat, ms);
        for (const auto& [a, u] : ms) {
            int v;
            Action dummy{};
            if (nodes < budget) v = search(u, seat, budget, nodes, dummy);
            else v = u.drawn ? score(u, seat) : u.payoffPlayed > 0 ? score(u, seat) + 200 : bestDiscard(u, seat).second;
            if (v > bestV) bestV = v, first = a;
        }
        return bestV;
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<SpiteMalice>(s); }

} // namespace

namespace beatlay {
std::unique_ptr<Match> spiteMaliceAt(const Setup& s, const SpitePosition& p) { return std::make_unique<SpiteMalice>(s, p); }
} // namespace beatlay

const GameInfo& spiteMaliceInfo() {
    static const GameInfo info{
        "spitemalice",
        "Spite and Malice",
        "Shedding",
        "Empty your pay-off pile first.",
        2,
        2,
        2,
        false,
        {
            {"payoff", "Pay-off pile", "Cards in each player's pay-off pile.", {"20 cards", "26 cards", "30 cards", "15 cards"}, 0},
            {"centre", "Centre stacks", "How many centre stacks may be in play at once.",
             {"Up to three", "Up to four", "Any number"}, 0},
            {"stockout", "Stock runs out", "What happens when a player can't draw.",
             {"The game is a draw", "Fewer pay-off cards wins"}, 0},
        },
        &create,
        31, // you start, with an Ace to play
    };
    return info;
}

} // namespace ct
