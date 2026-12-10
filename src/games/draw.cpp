// Five-Card Draw (docs/rules/draw.md): 2-6 players, fixed limit by default
// (pot limit and no limit as options). Antes (or blinds, an option), five
// cards each, a betting round, one draw of up to three cards (four when
// keeping an Ace, an option), a second betting round and the showdown.
// Jacks or better to open is an option. The betting, side pots and
// showdown are the poker family's (src/families/poker).
#include <algorithm>
#include <cstdlib>
#include <sstream>

#include "cards/table.hpp"
#include "families/chips/chips.hpp"
#include "families/poker/poker.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using namespace poker;

enum Opt { kOptStakes, kOptLength, kOptChips, kOptBetting, kOptForced, kOptOpeners, kOptDrawMax };
enum ZoneId { kZonePot = 1 };

Betting bettingOf(const Setup& s) { return static_cast<Betting>(std::clamp(s.opt(kOptBetting), 0, 2)); }

int value5(const std::vector<Card>& h) { return handValue(h.data(), static_cast<int>(h.size())); }

// A pair of Jacks or better.
bool hasOpeners(const std::vector<Card>& h) {
    const int v = value5(h);
    return categoryOf(v) >= kTwoPair || (categoryOf(v) == kPair && rankAt(v, 0) >= kJack);
}

// The usual draw: keep made hands, pairs and four to a flush or an
// open-ended straight; otherwise keep the high cards. The cards to throw.
// Beginner (sloppy) sometimes keeps a kicker or draws to an inside straight.
std::vector<Card> discardsFor(const std::vector<Card>& h, bool fourWithAce, bool sloppy, tabletop::Rng* rng) {
    const int v = value5(h);
    const int cat = categoryOf(v);
    std::vector<Card> out;
    if (cat >= kStraight) return out;
    int count[15] = {0};
    for (Card c : h) ++count[rankOf(c)];
    auto throwIf = [&](auto keep) {
        for (Card c : h)
            if (!keep(c)) out.push_back(c);
        return out;
    };
    if (cat == kQuads) return out;
    if (cat == kTrips || cat == kTwoPair) return throwIf([&](Card c) { return count[rankOf(c)] >= 2; });
    // Four to a flush.
    for (int s = 0; s < 4; ++s) {
        int k = 0;
        for (Card c : h) k += suitOf(c) == s;
        if (k == 4 && cat < kPair) return throwIf([&](Card c) { return suitOf(c) == s; });
    }
    if (cat == kPair) {
        const int p = rankAt(v, 0);
        int kicker = 0;
        for (Card c : h)
            if (rankOf(c) != p) kicker = std::max(kicker, rankOf(c));
        const bool keepKicker = sloppy && rng && kicker >= kKing && rng->below(2) == 0;
        return throwIf([&](Card c) { return rankOf(c) == p || (keepKicker && rankOf(c) == kicker); });
    }
    // Four in a row (or, sloppily, four of five in a row).
    int mask = 0;
    for (Card c : h) mask |= 1 << rankOf(c);
    if (mask & (1 << kAce)) mask |= 2;
    for (int lo = 1; lo <= 11; ++lo)
        if (((mask >> lo) & 0xF) == 0xF) {
            int hi = lo + 3;
            return throwIf([&](Card c) {
                const int r = rankOf(c) == kAce && lo == 1 ? 1 : rankOf(c);
                return r >= lo && r <= hi;
            });
        }
    if (sloppy && rng && rng->below(3) == 0)
        for (int lo = 1; lo <= 10; ++lo) {
            const int m = (mask >> lo) & 0x1F;
            if (__builtin_popcount(static_cast<unsigned>(m)) == 4)
                return throwIf([&](Card c) {
                    const int r = rankOf(c) == kAce && lo == 1 ? 1 : rankOf(c);
                    return r >= lo && r <= lo + 4;
                });
        }
    // Nothing: keep an Ace alone when four may be drawn, else the two highest.
    std::vector<Card> high = h;
    std::sort(high.begin(), high.end(), [](Card a, Card b) { return rankOf(a) > rankOf(b); });
    if (fourWithAce && rankOf(high[0]) == kAce && !sloppy) return std::vector<Card>(high.begin() + 1, high.end());
    return std::vector<Card>(high.begin() + 2, high.end());
}

// A hand in rank order, low to high (suits break ties), so pairs sit together.
std::vector<Card> byRank(const std::vector<Card>& h) {
    std::vector<Card> v = h;
    std::sort(v.begin(), v.end(), [](Card a, Card b) { return rankOf(a) * 4 + suitOf(a) < rankOf(b) * 4 + suitOf(b); });
    return v;
}

const char* const kRoundName[] = {"Before the draw", "After the draw", "Showdown"};

class Draw : public PokerMatch {
public:
    explicit Draw(const Setup& s) : PokerMatch(s, bettingOf(s), startChipsFor(s.opt(kOptChips))) { startHand(nullptr); }
    Draw(const Setup& s, const DrawPosition& p) : PokerMatch(s, bettingOf(s), startChipsFor(s.opt(kOptChips))) {
        if (!p.chips.empty()) chips_ = p.chips;
        chips_.resize(static_cast<size_t>(seats()), startChipsFor(s.opt(kOptChips)));
        for (int i = 0; i < seats(); ++i)
            if (at(chips_, i) <= 0) at(out_, i) = 1;
        handNo_ = p.hand - 1;
        startHand(&p);
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Draw>(*this); }

    // ---- Rules --------------------------------------------------------------

    bool isLegal(const Action& a) const override {
        if (a.type != kDraw) return PokerMatch::isLegal(a);
        if (phase_ != kDrawing || a.seat != turn_ || a.seat < 0 || a.seat >= seats()) return false;
        return drawAllowed(a.seat, a.args);
    }

    std::vector<Action> legalActions(int seat) const override {
        if (phase_ != kDrawing) return PokerMatch::legalActions(seat);
        std::vector<Action> v;
        if (seat != turn_) return v;
        const auto& h = at(holes_, seat);
        for (int mask = 0; mask < 32; ++mask) {
            std::vector<Card> d;
            for (int i = 0; i < 5; ++i)
                if (mask >> i & 1) d.push_back(h[static_cast<size_t>(i)]);
            if (drawAllowed(seat, d)) v.push_back({kDraw, seat, d});
        }
        return v;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        if (phase_ != kDrawing) return PokerMatch::pick(viewer, sel, p);
        PickResult r;
        if (viewer != turn_) return r;
        const auto shown = byRank(at(holes_, viewer));
        if (p.kind == Pick::CardPick && p.zone == kZoneHand) {
            toggle(sel, p, static_cast<size_t>(maxDraw()));
            return r;
        }
        if (p.kind == Pick::ButtonPick && p.button == kBtnDraw) {
            const Action a{kDraw, viewer, selectedCards(sel, kZoneHand, shown)};
            if (isLegal(a)) {
                r.act = true;
                r.action = a;
                sel.clear();
            }
        }
        return r;
    }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int n = seats();
        const int v = viewer < 0 ? 0 : viewer;
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Five-Card Draw. Everyone starts with " + chipsText(startChipsFor(setup_.opt(kOptChips))) +
                         ". You get five cards; after a round of betting you may change some of them, once, and then "
                         "there is a second round of betting. The best poker hand wins the pot. " + lengthText() + ".",
                     kPointNothing});
        t.push_back({"These are your five cards. Nobody else sees them. When it is time to draw, click the cards "
                     "you want to throw away.",
                     kZoneHand});
        t.push_back({"The other players' cards stay face down until the showdown. After the draw their name plates "
                     "say how many cards they changed: a player who changes none may well have a straight or better.",
                     kZoneOpponent + (v + 1) % n});
        t.push_back({"The pot - every chip bet this hand - is here.", kZonePot});
        t.push_back({forcedText(), kPointNothing});
        t.push_back({bettingText(), kPointButtons});
        t.push_back({"The name plates show everyone's chips, their bet this round, the dealer (D) and, after the "
                     "draw, how many cards each player drew.",
                     kPointTags});
        t.push_back({"The stakes, the hand number and the round are here. Hands rank, from high to low: straight "
                     "flush, four of a kind, full house, flush, straight, three of a kind, two pair, a pair, high card.",
                     kPointSidebar});
        t.push_back({"Every bet and every draw is written here.", kPointLog});
        t.push_back({"This line always says what to do now.", kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        if (seat != turn_) return "Waiting for " + seatName(turn_) + ".";
        const auto& h = at(holes_, seat);
        const int v = value5(h);
        std::string s = std::string(kRoundName[std::clamp(street_, 0, 2)]) + ": you hold " + handName(v) + ". ";
        if (phase_ == kDrawing) {
            s += std::string("Click the cards you want to change (up to three") +
                 (maxDraw() == 4 ? ", or four if the card you keep is an Ace" : "") +
                 ") and press Draw, or Stand pat to keep all five. ";
            const auto d = discardsFor(h, maxDraw() == 4, false, nullptr);
            s += d.empty() ? "A hand this good is usually kept whole."
                 : categoryOf(v) >= kPair ? "Most players keep their pairs and change the rest."
                 : d.size() == 1 ? "Four cards to a flush or a straight are worth drawing one card to."
                                 : "With nothing, keep your highest cards and hope.";
            return s;
        }
        const int toCall = currentBet_ - at(committed_, seat);
        s += "The pot is " + std::to_string(pot()) + ". ";
        if (toCall > 0) s += "To stay in you must call " + std::to_string(std::min(toCall, at(chips_, seat))) + ", or fold. ";
        else if (street_ == 0 && openersRule() && !hasOpeners(h))
            s += "Without a pair of Jacks or better you may not open the betting: check. ";
        else s += "Nobody has bet, so you may check, or bet. ";
        if (street_ == 0)
            s += categoryOf(v) >= kTwoPair || (categoryOf(v) == kPair && rankAt(v, 0) >= kJack)
                     ? "This is a good hand before the draw."
                     : "Small pairs and four-card draws are worth a cheap call; little else is.";
        else
            s += "Think about how many cards the others drew: someone who stood pat probably has a straight or better.";
        return s;
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        if (phase_ == kOver || seat != turn_) return {};
        if (phase_ == kDrawing) {
            Action a{kDraw, seat, discardsFor(at(holes_, seat), maxDraw() == 4, level <= 1, &rng)};
            if (!isLegal(a)) a.args.clear();
            return a;
        }
        Action a = level <= 1 ? beginner(seat, rng) : level == 2 ? normal(seat, rng) : expert(seat, rng);
        if (!isLegal(a)) a = callOrCheck(seat);
        return a;
    }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc;
        const int n = seats();
        const bool seated = viewer >= 0 && viewer < n;
        const int view = seated ? viewer : 0;
        const auto waiting = waitingOn();
        const bool drawingNow = seated && phase_ == kDrawing && viewer == turn_;
        for (int s = 0; s < n; ++s) {
            SeatTag t;
            t.seat = s;
            t.line2 = tagLine(s);
            t.active = std::find(waiting.begin(), waiting.end(), s) != waiting.end();
            const auto& h = at(holes_, s);
            const bool live = !h.empty() && !at(folded_, s);
            if (s == view && seated) {
                t.x = kScreenW / 2;
                t.y = 560;
                Zone z = handZone(byRank(h), {}, drawingNow ? sel : std::vector<Pick>{});
                for (SceneCard& c : z.cards) {
                    c.dim = at(folded_, s) != 0;
                    c.glow = at(winners_, s) != 0;
                }
                sc.zones.push_back(z);
                sc.tags.push_back(t);
                continue;
            }
            float x, y;
            if (s == view) {
                x = kScreenW / 2;
                y = 620;
                t.x = x;
                t.y = 560;
            } else {
                const auto p = place(s, view);
                x = p.first;
                y = p.second;
                t.x = x;
                t.y = y + 52;
            }
            Zone z;
            z.id = kZoneOpponent + s;
            z.lay = Lay::Fan;
            z.scale = 0.6f;
            if (live)
                for (Card c : at(shown_, s) ? byRank(h) : h) {
                    SceneCard k;
                    if (at(shown_, s)) {
                        k.card = c;
                        k.glow = at(winners_, s) != 0;
                    } else {
                        k.up = false;
                    }
                    z.cards.push_back(k);
                }
            const float w = kCardW * 0.6f * (1 + 4 * 0.62f);
            z.x = x - w / 2;
            z.y = y - 30;
            sc.zones.push_back(z);
            sc.tags.push_back(t);
        }

        Zone b;
        b.id = kZonePot;
        b.lay = Lay::Pile;
        b.x = kScreenW / 2 - kCardW / 2;
        b.y = 255;
        b.count = static_cast<int>(deck_.size());
        for (size_t i = 0; i < std::min<size_t>(deck_.size(), 1); ++i) b.cards.push_back(SceneCard{kNoCard, false});
        b.label = "Pot " + std::to_string(pot());
        sc.zones.push_back(b);

        if (phase_ == kOver) {
            sc.prompt = resultText();
        } else if (phase_ == kDrawing) {
            if (drawingNow) {
                const auto picked = selectedCards(sel, kZoneHand, byRank(at(holes_, viewer)));
                const bool ok = drawAllowed(viewer, picked);
                sc.prompt = "Click the cards to throw away (up to " + std::to_string(maxDraw()) + "), then draw.";
                if (maxDraw() == 4) sc.prompt = "Click the cards to throw away (up to 3, or 4 keeping an Ace), then draw.";
                sc.buttons.push_back({kBtnDraw, picked.empty() ? "Stand pat" : "Draw " + std::to_string(picked.size()), ok});
            } else {
                sc.prompt = "Waiting for " + seatName(turn_) + " to draw.";
            }
        } else {
            addBetting(sc, viewer);
            if (seated && viewer == turn_ && street_ == 0 && openersRule() && currentBet_ == 0 && !mayOpen(viewer))
                sc.prompt = "You need a pair of Jacks or better to open. Check.";
        }

        sc.sidebar.push_back("Hand " + std::to_string(handNo_) + (handsLimit() ? " of " + std::to_string(handsLimit()) : ""));
        sc.sidebar.push_back(blinds() ? "Blinds " + std::to_string(smallBet() / 2) + " / " + std::to_string(smallBet())
                                      : "Ante " + std::to_string(anteAmount()) +
                                            (openersRule() ? ", Jacks or better to open" : ""));
        sc.sidebar.push_back(betting_ == kFixedLimit ? "Fixed limit: bets " + std::to_string(smallBet()) + " / " +
                                                           std::to_string(bigBet())
                                                     : std::string(bettingName(betting_)));
        if (risingEvery()) sc.sidebar.push_back("Stakes double every " + std::to_string(risingEvery()) + " hands");
        sc.sidebar.push_back(std::string(phase_ == kDrawing ? "The draw" : kRoundName[std::clamp(street_, 0, 2)]) +
                             "   pot " + std::to_string(pot()));
        addPotLines(sc);
        if (!lastResult_.empty()) {
            sc.sidebar.push_back("");
            sc.sidebar.push_back("Last hand: " + lastResult_);
        }
        return sc;
    }

protected:
    void doApply(const Action& a) override {
        if (a.type != kDraw) {
            PokerMatch::doApply(a);
            return;
        }
        const int s = a.seat;
        auto& h = at(holes_, s);
        const int k = static_cast<int>(a.args.size());
        if (static_cast<int>(deck_.size()) < k) {
            // The pack has run out: the earlier discards are shuffled and go under it.
            rng_.shuffle(discards_);
            deck_.insert(deck_.begin(), discards_.begin(), discards_.end());
            discards_.clear();
            note("The pack has run out: the discards are shuffled to make a new one.");
        }
        removeCards(h, a.args);
        discards_.insert(discards_.end(), a.args.begin(), a.args.end());
        at(myDiscards_, s).insert(at(myDiscards_, s).end(), a.args.begin(), a.args.end());
        std::vector<Card> got;
        for (int i = 0; i < k; ++i) {
            got.push_back(deck_.back());
            deck_.pop_back();
            h.push_back(got.back());
        }
        at(drawn_, s) = k;
        say(k == 0 ? seatName(s) + " stands pat." : seatName(s) + " draws " + std::to_string(k) + (k == 1 ? " card." : " cards."));
        if (k) say("You throw away " + listCards(a.args) + " and draw " + listCards(got) + ".", s);
        // The next player still in draws; after the last, the second round of betting.
        const int n = seats();
        for (int i = 1; i <= n; ++i) {
            const int t = (s + i) % n;
            if (t == firstDrawer_) break;
            if (inHand(t)) {
                turn_ = t;
                return;
            }
        }
        phase_ = kBetting;
        street_ = 1;
        resetRound(smallBet(), bigBet());
        turn_ = button_;
        next(button_);
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // Unknown: the other players' cards (unless shown), their discards,
        // and the pack. A seat knows its own discards.
        std::vector<Card*> slots;
        for (int s = 0; s < seats(); ++s)
            if (s != seat && !at(shown_, s))
                for (Card& c : at(holes_, s)) slots.push_back(&c);
        for (Card& c : deck_) slots.push_back(&c);
        for (Card& c : discards_)
            if (!hasCard(at(myDiscards_, seat), c)) slots.push_back(&c);
        shuffleSlots(slots, rng);
    }

    void roundOver() override {
        if (street_ == 0) {
            if (openersRule() && currentBet_ == 0 && ableCount() >= 2) {
                redeal();
                return;
            }
            // The draw, from the dealer's left.
            phase_ = kDrawing;
            firstDrawer_ = -1;
            for (int i = 1; i <= seats() && firstDrawer_ < 0; ++i)
                if (inHand((button_ + i) % seats())) firstDrawer_ = (button_ + i) % seats();
            turn_ = firstDrawer_;
            note("The draw.");
            return;
        }
        street_ = 2;
        showdown();
    }
    void newHand() override { startHand(nullptr); }
    int showdownValue(int s) const override { return value5(at(holes_, s)); }
    std::vector<Card> shownCards(int s) const override { return byRank(at(holes_, s)); }
    std::string nextHandNote() const override {
        if (risingEvery() && (handNo_ - 1) % risingEvery() == 0 && handNo_ > 1)
            return "\nThe stakes double: bets " + std::to_string(smallBet()) + " / " + std::to_string(bigBet()) + ".";
        return "";
    }
    std::string roles(int s) const override {
        std::string l;
        if (s == button_) l += " - D";
        if (blinds() && s == sbSeat_) l += " SB";
        if (blinds() && s == bbSeat_) l += " BB";
        if (at(drawn_, s) >= 0 && !at(holes_, s).empty() && !at(folded_, s))
            l += at(drawn_, s) == 0 ? " - pat" : " - drew " + std::to_string(at(drawn_, s));
        return l;
    }
    bool mayOpen(int s) const override { return street_ != 0 || !openersRule() || hasOpeners(at(holes_, s)); }
    int handsLimit() const override { return handsLimitFor(setup_.opt(kOptLength)); }
    std::string summaryCards(const std::vector<Card>& cs) const override { return shortCards(cs); }

private:
    std::vector<int> drawn_;                  // cards drawn this hand (-1: not yet)
    std::vector<Card> discards_;              // this hand's thrown cards
    std::vector<std::vector<Card>> myDiscards_; // each seat's own, which it knows
    int firstDrawer_ = -1, sbSeat_ = -1, bbSeat_ = -1;

    bool blinds() const { return setup_.opt(kOptForced) == 1; }
    bool openersRule() const { return !blinds() && setup_.opt(kOptOpeners) == 1; }
    int maxDraw() const { return setup_.opt(kOptDrawMax) == 1 ? 4 : 3; }
    int risingEvery() const { return risingEveryFor(setup_.opt(kOptStakes)); }
    int level() const { return risingEvery() ? std::min(10, (std::max(handNo_, 1) - 1) / risingEvery()) : 0; }
    int anteAmount() const { return 10 << level(); }
    int smallBet() const { return 40 << level(); }
    int bigBet() const { return 80 << level(); }
    std::string lengthText() const {
        if (!handsLimit()) return "The game goes on until one player has all the chips";
        return "The game lasts " + std::to_string(handsLimit()) + " hands, unless one player wins all the chips first";
    }
    std::string forcedText() const {
        std::string s = blinds() ? "Before the deal the two players after the dealer put in blinds of " +
                                       std::to_string(smallBet() / 2) + " and " + std::to_string(smallBet()) + "."
                                 : "Before the deal everyone puts in an ante of " + std::to_string(anteAmount()) + ".";
        s += " Betting starts from the dealer's left (after the blinds). Each player in turn folds, calls, checks or "
             "raises.";
        if (openersRule())
            s += " To make the first bet you need a pair of Jacks or better; if nobody can, the cards are dealt again "
                 "and everyone antes again.";
        return s;
    }
    std::string bettingText() const {
        if (betting_ == kNoLimit)
            return "These buttons are your choices. No limit: a bet is at least " + std::to_string(smallBet()) +
                   " and a raise at least the last raise, up to all your chips.";
        if (betting_ == kPotLimit)
            return "These buttons are your choices. Pot limit: a bet is at least " + std::to_string(smallBet()) +
                   " and at most the pot, counting your call.";
        return "These buttons are your choices. Fixed limit: bets and raises are " + std::to_string(smallBet()) +
               " before the draw and " + std::to_string(bigBet()) +
               " after it, with at most a bet and three raises a round.";
    }

    bool drawAllowed(int seat, const std::vector<Card>& d) const {
        const auto& h = at(holes_, seat);
        if (!inHand(seat) || !hasAll(h, d)) return false;
        for (size_t i = 0; i < d.size(); ++i)
            for (size_t j = i + 1; j < d.size(); ++j)
                if (d[i] == d[j]) return false;
        if (d.size() <= 3) return true;
        if (d.size() != 4 || maxDraw() != 4) return false;
        std::vector<Card> keep = h;
        removeCards(keep, d);
        return rankOf(keep[0]) == kAce;
    }

    // ---- The hand -------------------------------------------------------------

    void startHand(const DrawPosition* fixed) {
        const int n = seats();
        int alive = 0;
        for (int s = 0; s < n; ++s) alive += !at(out_, s);
        if (!beginHand()) return;
        button_ = fixed ? fixed->dealer : nextLive(button_ < 0 ? n - 1 - 1 : button_);
        if (fixed && at(out_, button_)) button_ = nextLive(button_);
        if (alive == 2) {
            sbSeat_ = button_;
            bbSeat_ = nextLive(button_);
        } else {
            sbSeat_ = nextLive(button_);
            bbSeat_ = nextLive(sbSeat_);
        }
        note("Hand " + std::to_string(handNo_) + ": " + seatName(button_) + " deals.");
        if (blinds()) {
            const int sb = std::min(smallBet() / 2, at(chips_, sbSeat_)), bb = std::min(smallBet(), at(chips_, bbSeat_));
            // Posted after the deal below (put() counts towards this round).
            dealHands(fixed);
            resetRound(smallBet(), smallBet());
            put(sbSeat_, sb);
            put(bbSeat_, bb);
            note(seatName(sbSeat_) + " posts the small blind, " + std::to_string(sb) + "; " + seatName(bbSeat_) +
                 " posts the big blind, " + std::to_string(bb) + ".");
            currentBet_ = smallBet();
            lastRaise_ = smallBet();
            fullRaiseLevel_ = smallBet();
            bets_ = 1;
            turn_ = bbSeat_;
            next(bbSeat_);
            return;
        }
        anteUp();
        dealHands(fixed);
        resetRound(smallBet(), smallBet());
        turn_ = button_;
        next(button_);
    }

    void anteUp() {
        for (int s = 0; s < seats(); ++s)
            if (!at(out_, s)) ante(s, std::min(anteAmount(), at(chips_, s)));
        note("Everyone antes " + std::to_string(anteAmount()) + ".");
    }

    void dealHands(const DrawPosition* fixed) {
        const int n = seats();
        deck_ = makeDeck();
        discards_.clear();
        myDiscards_.assign(static_cast<size_t>(n), {});
        drawn_.assign(static_cast<size_t>(n), -1);
        for (auto& h : holes_) h.clear();
        if (fixed) {
            std::vector<Card> used = fixed->stock;
            for (int s = 0; s < n && s < static_cast<int>(fixed->hands.size()); ++s)
                if (!at(out_, s)) {
                    at(holes_, s) = fixed->hands[static_cast<size_t>(s)];
                    used.insert(used.end(), at(holes_, s).begin(), at(holes_, s).end());
                }
            removeCards(deck_, used);
            rng_.shuffle(deck_);
            deck_.insert(deck_.end(), fixed->stock.rbegin(), fixed->stock.rend()); // the front is drawn first
        } else {
            // Five cards each, one at a time from the dealer's left.
            rng_.shuffle(deck_);
            for (int round = 0; round < 5; ++round)
                for (int i = 1; i <= n; ++i) {
                    const int s = (button_ + i) % n;
                    if (at(out_, s)) continue;
                    at(holes_, s).push_back(deck_.back());
                    deck_.pop_back();
                }
        }
        for (int s = 0; s < n; ++s)
            if (!at(holes_, s).empty()) say("You are dealt " + listCards(byRank(at(holes_, s))) + ".", s);
    }

    // Nobody could open: the cards are thrown in and dealt again; the pot stays.
    void redeal() {
        note("Nobody can open. The cards are thrown in and dealt again, and everyone antes again.");
        anteUp();
        dealHands(nullptr);
        resetRound(smallBet(), smallBet());
        turn_ = button_;
        next(button_);
    }

    // ---- Computer players -----------------------------------------------------

    // Before the draw: 3 strong (two pair or better), 2 openers, 1 a small
    // pair or a four-card draw, 0 nothing. After it: by the made hand, and
    // against players who stood pat.
    int strength(int seat) const {
        const auto& h = at(holes_, seat);
        const int v = value5(h);
        const int cat = categoryOf(v);
        if (street_ == 0) {
            if (cat >= kTwoPair) return 3;
            if (cat == kPair) return rankAt(v, 0) >= kJack ? 2 : 1;
            return discardsFor(h, false, false, nullptr).size() == 1 ? 1 : 0;
        }
        int fewest = 9;
        for (int s = 0; s < seats(); ++s)
            if (s != seat && inHand(s)) fewest = std::min(fewest, at(drawn_, s));
        if (fewest == 0) return cat >= kFlush ? 3 : cat >= kStraight ? 2 : 0;
        if (fewest == 1) return cat >= kStraight ? 3 : cat >= kTwoPair ? 2 : 0;
        if (cat >= kTwoPair) return 3;
        if (cat == kPair) return rankAt(v, 0) >= kJack ? 2 : 1;
        return 0;
    }

    Action beginner(int seat, tabletop::Rng& rng) const {
        const int toCall = currentBet_ - at(committed_, seat);
        const int cat = categoryOf(value5(at(holes_, seat)));
        int st = cat >= kTwoPair ? 3 : cat == kPair ? 2 : 0;
        if (st == 0 && rng.below(3) == 0) st = 1;
        if (st == 3 && (betting_ == kFixedLimit || rng.below(2) == 0)) return raiseTo(seat, currentBet_ + pot() + std::max(0, toCall)); // over-bets its good hands
        if (rng.below(12) == 0) return raiseTo(seat, currentBet_ + pot() / 2);
        if (toCall <= 0) return callOrCheck(seat);
        if (st >= 2) return callOrCheck(seat);
        if (st == 1) return toCall <= bigBet() || rng.below(2) ? callOrCheck(seat) : foldOrCheck(seat);
        return foldOrCheck(seat);
    }

    Action normal(int seat, tabletop::Rng& rng) const {
        const int toCall = currentBet_ - at(committed_, seat);
        const int p = pot();
        // Short-handed, hands are worth more: one or two opponents rarely hold much.
        const int opp = activeOpponents(seat);
        const int st = std::min(3, strength(seat) + (opp <= 1 ? 1 : opp == 2 && strength(seat) >= 1 ? 1 : 0));
        if (st == 3) return toCall > 0 && rng.below(3) == 0 ? callOrCheck(seat) : raiseTo(seat, currentBet_ + (p + toCall) * 2 / 3);
        if (st == 2) {
            if (toCall <= 0) return raiseTo(seat, p / 2);
            return toCall * 2 <= p + bigBet() ? callOrCheck(seat) : foldOrCheck(seat);
        }
        if (st == 1) return toCall * 4 <= p + smallBet() ? callOrCheck(seat) : foldOrCheck(seat);
        return foldOrCheck(seat);
    }

    // Chance to win (thousandths). Before the draw every hand still in is
    // dealt at random (an opener or raiser holds Jacks or better, a caller
    // a pair or a draw) and draws as most players do; after it, each other
    // hand must fit the number of cards it drew (none: a straight or better;
    // one: two pair or better; two: three of a kind; three: a pair) and, if
    // it bet after the draw, be two pair or better.
    int equity(int seat, int sims, tabletop::Rng& rng) const {
        const int n = seats();
        const bool before = street_ == 0;
        std::vector<Card> known = at(holes_, seat);
        known.insert(known.end(), at(myDiscards_, seat).begin(), at(myDiscards_, seat).end());
        Sampler deal;
        for (Card c = 0; c < 52; ++c)
            if (!hasCard(known, c)) deal.pool.push_back(c);
        std::vector<int> opps;
        for (int s = 0; s < n; ++s)
            if (s != seat && inHand(s)) opps.push_back(s);
        const int poolSize = deal.size();
        long long score = 0;
        for (int k = 0; k < sims; ++k) {
            int pos = 0;
            auto drawFrom = [&](std::vector<Card>& h, const std::vector<Card>& d) {
                for (Card c : d) {
                    if (pos >= poolSize) return; // the pack is short: stand pat
                    deal.take(pos, rng);
                    *std::find(h.begin(), h.end(), c) = deal[pos++];
                }
            };
            std::vector<Card> mine = at(holes_, seat);
            if (before) drawFrom(mine, discardsFor(mine, maxDraw() == 4, false, nullptr));
            const int myValue = value5(mine);
            int better = 0, ties = 0;
            for (int s : opps) {
                if (pos + 5 > poolSize) break;
                std::vector<Card> h(5);
                for (int tries = 0; tries < 6; ++tries) {
                    for (int i = 0; i < 5; ++i) {
                        deal.take(pos + i, rng);
                        h[static_cast<size_t>(i)] = deal[pos + i];
                    }
                    if (fits(s, h)) break;
                }
                pos += 5;
                if (before) drawFrom(h, discardsFor(h, maxDraw() == 4, false, nullptr));
                const int v = value5(h);
                if (v > myValue) {
                    better = 1;
                    break;
                }
                ties += v == myValue;
            }
            if (!better) score += 1000 / (1 + ties);
        }
        return static_cast<int>(score / std::max(1, sims));
    }
    bool fits(int s, const std::vector<Card>& h) const {
        const int v = value5(h), cat = categoryOf(v);
        if (street_ == 0) {
            if (at(raisedOn_, s) & 1) return hasOpeners(h);
            if (at(calledOn_, s) & 1) return cat >= kPair || discardsFor(h, false, false, nullptr).size() == 1;
            return true;
        }
        if ((at(raisedOn_, s) & 2) && cat < kTwoPair) return false;
        switch (at(drawn_, s)) {
        case 0: return cat >= kStraight;
        case 1: return cat >= kTwoPair;
        case 2: return cat >= kTrips;
        case 3: return cat >= kPair;
        default: return true;
        }
    }

    Action expert(int seat, tabletop::Rng& rng) const {
        const int opp = activeOpponents(seat);
        const int eq = equity(seat, opp >= 3 ? 80 : 140, rng);
        return decideByEquity(seat, eq, street_ == 0, rng);
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Draw>(s); }

} // namespace

namespace poker {
std::unique_ptr<Match> drawAt(const Setup& s, const DrawPosition& p) { return std::make_unique<Draw>(s, p); }
} // namespace poker

const GameInfo& drawInfo() {
    static const GameInfo info{
        "draw",
        "Five-Card Draw",
        "Pub and casino",
        "Bet, change up to three cards, bet again.",
        2,
        6,
        5,
        false,
        {
            {"stakes", "Stakes", "The ante (10) or blinds (20 and 40), and bets (40 and 80); they may double as the game goes on.",
             {"Fixed", "Double every 10 hands", "Double every 5 hands"}, 0},
            poker::lengthOption(),
            poker::chipsOption(),
            poker::bettingOption(poker::kFixedLimit),
            {"forced", "Antes or blinds", "Everyone antes before the deal, or two players put in blinds as in Hold'em.",
             {"Antes", "Blinds"}, 0},
            {"openers", "Opening", "Jacks or better: the first bet needs a pair of Jacks or better (with antes only).",
             {"Anything opens", "Jacks or better"}, 0, kOptForced, 1, 0},
            {"drawmax", "Cards to draw", "How many cards a player may change.",
             {"Up to three", "Four when keeping an Ace"}, 0},
        },
        &create,
        11, // you are dealt a pair of Jacks and act first
    };
    return info;
}

} // namespace ct
