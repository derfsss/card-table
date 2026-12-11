// War (docs/rules/war.md): 2-4 players turn their top cards at once; the
// highest takes them all, and a tie for highest is a war. No decisions:
// each person presses Turn.
#include <algorithm>

#include "cards/table.hpp"
#include "families/familygames/familygames.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using family::cardCount;

enum Opt { kOptWar, kOptShort, kOptLength };
enum ActType { kTurn = 0 };
enum Phase { kPlaying, kOver };
enum ZoneId { kZonePile = 100, kZonePlayed = 200 }; // + seat
enum ButtonId { kBtnTurn = 1 };

constexpr int kLimits[] = {0, 100, 250, 500};

struct Played {
    Card card = kNoCard;
    bool up = true;
};

class War : public Match {
public:
    explicit War(const Setup& s) : Match(s) {
        reset();
        std::vector<Card> deck = makeDeck();
        rng_.shuffle(deck);
        const int n = seats();
        // As many as divide evenly; any left over are set aside.
        const size_t each = deck.size() / static_cast<size_t>(n);
        for (size_t i = 0; i < each * static_cast<size_t>(n); ++i) piles_[i % static_cast<size_t>(n)].push_back(deck[i]);
        say("The cards are dealt face down: " + cardCount(static_cast<int>(each)) + " each" +
            (deck.size() % static_cast<size_t>(n) ? " (" + cardCount(static_cast<int>(deck.size() % static_cast<size_t>(n))) + " set aside)." : "."));
        startBattle();
    }
    War(const Setup& s, const family::Position& p) : Match(s) {
        reset();
        piles_ = p.hands;
        piles_.resize(static_cast<size_t>(seats()));
        startBattle();
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<War>(*this); }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        if (phase_ == kOver) return {};
        std::vector<int> w;
        for (int s = 0; s < seats(); ++s)
            if (mustTurn(s)) w.push_back(s);
        return w;
    }

    bool isLegal(const Action& a) const override {
        return phase_ == kPlaying && a.type == kTurn && a.args.empty() && a.seat >= 0 && a.seat < seats() && mustTurn(a.seat);
    }

    std::vector<Action> legalActions(int seat) const override {
        if (!isLegal({kTurn, seat, {}})) return {};
        return {{kTurn, seat, {}}};
    }

    // By cards held (the players out last, the last out first among them).
    std::vector<int> standings() const override {
        std::vector<int> in;
        for (int s = 0; s < seats(); ++s)
            if (!isOut(s)) in.push_back(s);
        auto drew = [&](int s) { return std::find(drawn_.begin(), drawn_.end(), s) != drawn_.end(); };
        std::stable_sort(in.begin(), in.end(), [&](int a, int b) {
            if (drew(a) != drew(b)) return drew(a);
            return held(a) > held(b);
        });
        for (auto it = out_.rbegin(); it != out_.rend(); ++it) in.push_back(*it);
        return in;
    }

    std::vector<int> winners() const override {
        if (!drawn_.empty()) return drawn_;
        const auto st = standings();
        if (isOut(st[0])) return {st[0]};
        std::vector<int> w;
        for (int s : st)
            if (!isOut(s) && held(s) == held(st[0])) w.push_back(s);
        return w;
    }

    std::string resultText() const override {
        const auto w = winners();
        if (!drawn_.empty()) return "A draw between " + family::listNames(*this, w) + ": nobody can finish the war.";
        const std::string after = " after " + countOf(battles_, "battle");
        if (w.size() > 1) return family::listNames(*this, w) + " tie with " + cardCount(held(w[0])) + after + "!";
        if (stopped_) return seatName(w[0]) + " wins with " + cardCount(held(w[0])) + after + "!";
        return seatName(w[0]) + " wins all the cards!";
    }

    // Cards held; a player who ran out says when ("went out 2nd").
    std::string resultScore(int s) const override {
        if (!isOut(s)) return cardCount(held(s));
        return family::wentOut(static_cast<int>(std::find(out_.begin(), out_.end(), s) - out_.begin()) + 1);
    }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int v = viewer < 0 ? 0 : viewer;
        const int o = (v + 1) % seats();
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to War. There are no choices to make: everyone turns their top card at the same time, "
                     "and the highest card takes them all. Whoever ends up with every card wins.",
                     kPointNothing});
        t.push_back({"This is your pile, face down. Card Table shows you its top card, the next one you will turn. "
                     "Press Turn (or click the pile) to turn it.",
                     kZonePile + v});
        t.push_back({"This is " + seatName(o) + "'s pile.", kZonePile + o});
        t.push_back({"The cards you turn go here. Aces are high, then King, Queen, Jack, 10 down to 2; suits don't "
                     "matter. The winner puts all the cards turned under their pile.",
                     kZonePlayed + v});
        t.push_back({std::string("If the highest cards are equal, it is a WAR: everyone puts ") +
                         (threeDown() ? "three cards" : "one card") +
                         " face down and turns another face up. The highest new card takes everything.",
                     kZonePlayed + o});
        t.push_back({"How many cards each player holds is shown on the name plates.", kPointTags});
        t.push_back({"What happened in the last battle, and the rules in play, are here.", kPointSidebar});
        t.push_back({"Every card turned is written here, newest at the bottom.", kPointLog});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        if (!mustTurn(seat)) return "Waiting for the others to turn their cards.";
        std::string t = "Press Turn to turn the top card of your pile";
        if (!pile(seat).empty() && !war_) t += " (the " + cardName(pile(seat).front()) + ")";
        t += ". ";
        if (war_)
            t += std::string("This is a war: you put ") + (threeDown() ? "three cards" : "one card") +
                 " face down and the next face up, and the highest of the new face-up cards wins everything on the table.";
        else
            t += "The highest card wins all the cards turned. If the highest cards are equal, there is a war.";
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
        const bool fresh = table_.empty() || std::all_of(table_.begin(), table_.end(), [](const auto& v) { return v.empty(); });
        const auto& shown = fresh ? last_ : table_;
        for (int s = 0; s < n; ++s) {
            const family::PileSpot sp = family::pileSpot(s, viewer, n);
            sc.zones.push_back(family::pileZone(kZonePile + s, pile(s), s == viewer, sp, s == viewer ? "Your pile" : ""));
            SeatTag t;
            t.seat = s;
            t.x = sp.tx;
            t.y = sp.ty;
            t.active = mustTurn(s);
            t.line2 = isOut(s) ? "Out" : cardCount(static_cast<int>(pile(s).size()));
            sc.tags.push_back(t);

            Zone z;
            z.id = kZonePlayed + s;
            z.lay = Lay::Fan;
            z.x = sp.cx;
            z.y = sp.cy;
            z.w = sp.side == 0 || sp.side == 2 ? 330 : 230;
            z.scale = sp.side == 0 || sp.side == 2 ? 1.0f : 0.8f; // across the table as big as your own
            z.showEmpty = s == viewer || (!seated && s == 0);
            const auto& mine = shown[static_cast<size_t>(s)];
            for (size_t i = 0; i < mine.size(); ++i) {
                SceneCard c{mine[i].up ? mine[i].card : kNoCard, mine[i].up};
                c.glow = fresh && s == lastWinner_ && i + 1 == mine.size();
                z.cards.push_back(c);
            }
            sc.zones.push_back(z);
        }

        const bool myTurn = seated && mustTurn(viewer);
        if (myTurn) sc.buttons.push_back({kBtnTurn, "Turn"});

        if (phase_ == kOver) sc.prompt = resultText();
        else if (myTurn) sc.prompt = war_ ? "War! Press Turn." : "Press Turn to turn your card.";
        else if (war_) sc.prompt = "War!";
        else sc.prompt = "Waiting for " + family::listNames(*this, waitingOn()) + ".";

        if (!lastText_.empty()) sc.sidebar.push_back(lastText_);
        if (war_) sc.sidebar.push_back("War in progress: " + cardCount(onTable()) + " at stake");
        sc.sidebar.push_back(std::string("A war: ") + (threeDown() ? "three" : "one") + " down, one up");
        sc.sidebar.push_back("Battles: " + std::to_string(battles_));
        if (limit() > 0) sc.sidebar.push_back("Stops after " + std::to_string(limit()) + " battles");
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer < 0 || viewer >= seats() || !mustTurn(viewer)) return r;
        if ((p.kind == Pick::ButtonPick && p.button == kBtnTurn) || p.zone == kZonePile + viewer) {
            r.act = true;
            r.action = {kTurn, viewer, {}};
            sel.clear();
        }
        return r;
    }

protected:
    void doApply(const Action& a) override {
        const int s = a.seat;
        if (std::all_of(table_.begin(), table_.end(), [](const auto& v) { return v.empty(); })) last_.assign(static_cast<size_t>(seats()), {});
        auto& mine = piles_[static_cast<size_t>(s)];
        auto& put = table_[static_cast<size_t>(s)];
        if (war_) {
            // Down cards first, keeping at least one to turn up (with the
            // "last card" rule a short player keeps their last card for it).
            int down = threeDown() ? 3 : 1;
            down = std::min(down, static_cast<int>(mine.size()) - 1);
            for (int i = 0; i < down; ++i) {
                put.push_back({mine.front(), false});
                mine.erase(mine.begin());
            }
            if (down > 0) say(seatName(s) + " puts " + cardCount(down) + " face down.");
        }
        const Card c = mine.front();
        mine.erase(mine.begin());
        put.push_back({c, true});
        seen_[static_cast<size_t>(c)] = true;
        say(seatName(s) + " turns the " + cardName(c) + ".");
        done_[static_cast<size_t>(s)] = true;
        if (waitingOn().empty()) resolve();
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // Cards nobody has seen (still in the piles from the deal, or put
        // face down in a war) could be any of them, anywhere. The seat keeps
        // its own top card. Seen cards stay in their pile, but the order they
        // were gathered in is unknown.
        std::vector<Card*> slots;
        for (int s = 0; s < seats(); ++s) {
            auto& p = piles_[static_cast<size_t>(s)];
            for (size_t i = s == seat ? 1 : 0; i < p.size(); ++i)
                if (!seen_[static_cast<size_t>(p[i])]) slots.push_back(&p[i]);
            for (Played& q : table_[static_cast<size_t>(s)])
                if (!q.up) slots.push_back(&q.card);
        }
        shuffleSlots(slots, rng);
        for (int s = 0; s < seats(); ++s) {
            auto& p = piles_[static_cast<size_t>(s)];
            size_t i = s == seat ? 1 : 0;
            while (i < p.size()) {
                size_t j = i;
                std::vector<Card*> run;
                while (j < p.size() && seen_[static_cast<size_t>(p[j])]) run.push_back(&p[j++]);
                if (run.size() > 1) shuffleSlots(run, rng);
                i = j + 1;
            }
        }
    }

private:
    std::vector<std::vector<Card>> piles_;   // top first
    std::vector<std::vector<Played>> table_; // this battle's cards, per seat
    std::vector<std::vector<Played>> last_;  // the last battle's, shown until the next card is turned
    std::vector<bool> done_;                 // turned in this step
    std::vector<bool> in_;                   // taking part in this step
    std::vector<bool> seen_;                 // per card: turned face up at some time
    std::vector<int> out_;
    std::vector<int> drawn_; // a drawn game: the players who share it
    Phase phase_ = kPlaying;
    bool war_ = false;
    bool stopped_ = false;
    int battles_ = 0;
    int lastWinner_ = -1;
    std::string lastText_;

    bool threeDown() const { return setup_.opt(kOptWar) == 1; }
    bool lastCardPlays() const { return setup_.opt(kOptShort) == 1; }
    int limit() const {
        const int o = setup_.opt(kOptLength);
        return o >= 0 && o < 4 ? kLimits[o] : 0;
    }
    const std::vector<Card>& pile(int s) const { return piles_[static_cast<size_t>(s)]; }
    bool isOut(int s) const { return std::find(out_.begin(), out_.end(), s) != out_.end(); }

public:
    bool seatOut(int s) const override { return isOut(s); }

private:
    int held(int s) const { return static_cast<int>(pile(s).size()); }
    bool mustTurn(int s) const {
        return phase_ == kPlaying && in_[static_cast<size_t>(s)] && !done_[static_cast<size_t>(s)] && !pile(s).empty();
    }
    int onTable() const {
        int k = 0;
        for (const auto& v : table_) k += static_cast<int>(v.size());
        return k;
    }
    // A seat's card in the current step: its last face-up card.
    Card upCard(int s) const {
        const auto& v = table_[static_cast<size_t>(s)];
        for (auto it = v.rbegin(); it != v.rend(); ++it)
            if (it->up) return it->card;
        return kNoCard;
    }

    void reset() {
        const auto n = static_cast<size_t>(seats());
        piles_.assign(n, {});
        table_.assign(n, {});
        last_.assign(n, {});
        done_.assign(n, false);
        in_.assign(n, false);
        seen_.assign(53, false);
        out_.clear();
        phase_ = kPlaying;
    }

    void goOut(int s) {
        if (isOut(s)) return;
        out_.push_back(s);
        say(seatName(s) + " has no cards left and is out.");
    }

    // A new battle: everyone with cards turns one.
    void startBattle() {
        war_ = false;
        for (int s = 0; s < seats(); ++s) {
            if (pile(s).empty()) goOut(s);
            in_[static_cast<size_t>(s)] = !isOut(s);
            done_[static_cast<size_t>(s)] = false;
        }
        int left = 0;
        for (int s = 0; s < seats(); ++s) left += in_[static_cast<size_t>(s)];
        if (left <= 1) finish(false);
    }

    void resolve() {
        int best = 0;
        std::vector<int> top;
        for (int s = 0; s < seats(); ++s) {
            if (!in_[static_cast<size_t>(s)]) continue;
            const int r = rankOf(upCard(s));
            if (r > best) best = r, top.clear();
            if (r == best) top.push_back(s);
        }
        if (top.size() == 1) {
            win(top[0]);
            return;
        }
        // A war: everyone still in takes part.
        say("War! " + family::listNames(*this, top) + " tie with " + rankPlural(best) + ".");
        const int need = (threeDown() ? 3 : 1) + 1;
        std::vector<int> part;
        for (int s = 0; s < seats(); ++s)
            if (in_[static_cast<size_t>(s)]) part.push_back(s);
        if (!lastCardPlays()) {
            // Anyone who can't complete the war loses (drops out).
            std::vector<int> able, shortOf;
            for (int s : part) (held(s) >= need ? able : shortOf).push_back(s);
            if (able.empty()) {
                // Nobody can: the one who runs out first loses - most cards left wins.
                int most = -1;
                for (int s : shortOf) most = std::max(most, held(s));
                std::vector<int> keep;
                for (int s : shortOf)
                    if (held(s) == most) keep.push_back(s);
                for (int s : shortOf)
                    if (held(s) != most) outWithCards(s);
                if (keep.size() == 1) {
                    win(keep[0]);
                    return;
                }
                say("Nobody can finish the war.");
                drawGame();
                return;
            }
            for (int s : shortOf) {
                say(seatName(s) + " hasn't enough cards for the war.");
                outWithCards(s);
            }
            if (able.size() == 1) {
                win(able[0]);
                return;
            }
            part = able;
        } else {
            // A player out of cards keeps their last card in play.
            bool anyCards = false;
            for (int s : part) anyCards = anyCards || !pile(s).empty();
            if (!anyCards) {
                say("Nobody has a card left for the war.");
                drawGame();
                return;
            }
        }
        war_ = true;
        for (int s = 0; s < seats(); ++s) {
            in_[static_cast<size_t>(s)] = std::find(part.begin(), part.end(), s) != part.end();
            done_[static_cast<size_t>(s)] = false;
        }
    }

    static std::string rankPlural(int r) {
        static const char* const w[] = {"Twos", "Threes", "Fours", "Fives", "Sixes", "Sevens", "Eights",
                                        "Nines", "Tens", "Jacks", "Queens", "Kings", "Aces"};
        return r >= 2 && r <= kAce ? w[r - 2] : "?";
    }

    // A player drops out of a war: their pile goes into the pot.
    void outWithCards(int s) {
        auto& p = piles_[static_cast<size_t>(s)];
        for (Card c : p) table_[static_cast<size_t>(s)].push_back({c, false});
        p.clear();
        in_[static_cast<size_t>(s)] = false;
        goOut(s);
    }

    void win(int w) {
        std::vector<Card> got;
        for (const auto& v : table_)
            for (const Played& q : v) got.push_back(q.card);
        // Gathered up in no special order, and put under the winner's pile.
        rng_.shuffle(got);
        auto& p = piles_[static_cast<size_t>(w)];
        p.insert(p.end(), got.begin(), got.end());
        ++battles_;
        lastWinner_ = w;
        lastText_ = seatName(w) + " won " + cardCount(static_cast<int>(got.size())) + (war_ ? " in a war" : "");
        say(seatName(w) + " wins " + cardCount(static_cast<int>(got.size())) + " with the " + cardName(upCard(w)) + ".");
        last_ = table_;
        for (auto& v : last_)
            for (Played& q : v)
                if (!q.up) q.card = kNoCard; // shown face down: the value isn't needed
        for (auto& v : table_) v.clear();
        startBattle();
        if (phase_ == kPlaying && limit() > 0 && battles_ >= limit()) finish(true);
    }

    void drawGame() {
        // The players still in share the result; the cards go back to their owners.
        for (int s = 0; s < seats(); ++s)
            if (in_[static_cast<size_t>(s)]) drawn_.push_back(s);
        last_ = table_;
        for (auto& v : last_)
            for (Played& q : v)
                if (!q.up) q.card = kNoCard;
        for (int s = 0; s < seats(); ++s) {
            auto& p = piles_[static_cast<size_t>(s)];
            for (const Played& q : table_[static_cast<size_t>(s)]) p.push_back(q.card); // back to their owners
            table_[static_cast<size_t>(s)].clear();
        }
        finish(true);
    }

    // No end-of-hand box: the result box gives the cards each player holds
    // and why the game ended.
    void finish(bool stopped) {
        phase_ = kOver;
        stopped_ = stopped;
        if (stopped && drawn_.empty()) say("The game stops after " + countOf(battles_, "battle") + ": the most cards wins.");
        say(resultText());
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<War>(s); }

} // namespace

namespace family {
std::unique_ptr<Match> warAt(const Setup& s, const Position& p) { return std::make_unique<War>(s, p); }
} // namespace family

const GameInfo& warInfo() {
    static const GameInfo info{
        "war",
        "War",
        "Family games",
        "Higher card wins; ties go to war.",
        2,
        4,
        2,
        false,
        {
            {"war", "Cards in a war", "How many cards each player puts face down in a war before turning one up.",
             {"One face down", "Three face down"}, 0},
            {"short", "Short of cards in a war", "What happens to a player without enough cards to finish a war.",
             {"They lose", "Their last card plays on"}, 0},
            {"length", "Length of the game",
             "Play until one player has every card, or stop after a set number of battles: then the most cards wins.",
             {"Until one has all the cards", "Stop after 100 battles", "Stop after 250 battles", "Stop after 500 battles"}, 0},
        },
        &create,
        7, // the first war comes in the fourth battle
    };
    return info;
}

} // namespace ct
