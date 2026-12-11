// Durak (docs/rules/durak.md): 2-6 players, a 36-card pack. Attack with
// cards the defender must beat; others throw in cards of ranks already on
// the table. Whoever is left holding cards at the end is the fool.
#include <algorithm>
#include <sstream>

#include "cards/table.hpp"
#include "families/beatlay/beatlay.hpp"
#include "families/shedding/shedding.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using shedding::listCards;

enum Opt { kOptVariant, kOptThrowIn, kOptFirstBout, kOptDeals };
enum ActType { kAttack = 0, kBeat = 1, kTake = 2, kDone = 3, kTransfer = 4 };
enum Phase { kPlaying, kOver };
enum ZoneId { kZoneStock = 1, kZoneTrump = 2, kZoneDiscard = 3, kZoneTable = 10 }; // table: + pair (0..5)
enum ButtonId { kBtnTake = 1, kBtnDone = 2, kBtnTransfer = 3 };

constexpr int kHandSize = 6;
constexpr int kSearchStock = 12; // the Expert looks ahead from this many stock cards

class Durak : public Match {
public:
    explicit Durak(const Setup& s) : Match(s) {
        losses_.assign(static_cast<size_t>(seats()), 0);
        dealer_ = seats() - 1;
        startDeal();
    }
    Durak(const Setup& s, const beatlay::DurakPosition& p) : Match(s) {
        const int n = seats();
        losses_ = p.losses.empty() ? std::vector<int>(static_cast<size_t>(n), 0) : p.losses;
        hands_ = p.hands;
        hands_.resize(static_cast<size_t>(n));
        known_.assign(static_cast<size_t>(n), {});
        stock_ = p.stock;
        trumpCard_ = stock_.empty() ? makeCard(p.trump, 6) : stock_[0];
        trump_ = stock_.empty() ? p.trump : suitOf(stock_[0]);
        dealNo_ = 1;
        dealer_ = (p.attacker + n - 1) % n;
        firstBout_ = false;
        phase_ = kPlaying;
        startBout(p.attacker);
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Durak>(*this); }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        if (phase_ == kPlaying) return {turn_};
        return {};
    }

    bool isLegal(const Action& a) const override {
        if (phase_ != kPlaying || a.seat != turn_) return false;
        const bool defending = a.seat == defender_;
        switch (a.type) {
        case kAttack: return !defending && a.args.size() == 1 && mayThrow(a.seat, a.args[0]);
        case kDone: return !defending && a.args.empty() && !table_.empty();
        case kBeat:
            return defending && a.args.size() == 2 && a.args[0] >= 0 && a.args[0] < static_cast<int>(table_.size()) &&
                   table_[static_cast<size_t>(a.args[0])].second == kNoCard && hasCard(hand(a.seat), a.args[1]) &&
                   beats(a.args[1], table_[static_cast<size_t>(a.args[0])].first);
        case kTake: return defending && a.args.empty();
        case kTransfer: return defending && a.args.size() == 1 && mayTransfer(a.args[0]);
        }
        return false;
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (phase_ != kPlaying || seat != turn_) return v;
        const auto shown = shownHand(seat);
        if (seat != defender_) {
            for (Card c : shown)
                if (mayThrow(seat, c)) v.push_back({kAttack, seat, {c}});
            if (!table_.empty()) v.push_back({kDone, seat, {}});
            return v;
        }
        for (int i = 0; i < static_cast<int>(table_.size()); ++i) {
            if (table_[static_cast<size_t>(i)].second != kNoCard) continue;
            for (Card c : shown)
                if (beats(c, table_[static_cast<size_t>(i)].first)) v.push_back({kBeat, seat, {i, c}});
        }
        for (Card c : shown)
            if (mayTransfer(c)) v.push_back({kTransfer, seat, {c}});
        v.push_back({kTake, seat, {}});
        return v;
    }

    std::vector<int> standings() const override {
        std::vector<int> order(static_cast<size_t>(seats()));
        for (int s = 0; s < seats(); ++s) order[static_cast<size_t>(s)] = s;
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
            const int la = losses_[static_cast<size_t>(a)], lb = losses_[static_cast<size_t>(b)];
            if (la != lb) return la < lb;
            return lastPlace(a) < lastPlace(b);
        });
        return order;
    }

    // Durak has only a loser: everyone who was the fool least often wins.
    std::vector<int> winners() const override {
        std::vector<int> w;
        const int best = *std::min_element(losses_.begin(), losses_.end());
        for (int s : standings())
            if (losses_[static_cast<size_t>(s)] == best) w.push_back(s);
        return w;
    }

    std::string resultText() const override {
        if (dealsLimit() == 1) {
            if (lastFool_ < 0) return "A draw: nobody is left holding cards.";
            return seatName(lastFool_) + " is the durak - the fool!";
        }
        const auto w = winners();
        const int l = losses_[static_cast<size_t>(w[0])];
        std::string names;
        for (size_t i = 0; i < w.size(); ++i) names += (i ? (i + 1 == w.size() ? " and " : ", ") : "") + seatName(w[i]);
        return names + (w.size() == 1 ? " wins" : " win") + (l == 0 ? ", never the fool!" : l == 1 ? ", the fool only once!" : ", the fool " + std::to_string(l) + " times!");
    }

    std::string resultScore(int s) const override {
        if (dealsLimit() == 1) return s == lastFool_ ? "the fool" : "safe";
        const int l = losses_[static_cast<size_t>(s)];
        return l == 0 ? "never the fool" : "the fool " + foolTimes(l);
    }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int n = seats();
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Durak. There is no winner, only a loser: the last player left holding cards is the "
                     "durak, the fool. Get rid of your cards by attacking and by beating off attacks.",
                     kPointNothing});
        t.push_back({"These are your cards. Only Sixes up to Aces are used. In each suit Ace is high, Six low.",
                     kZoneHand});
        t.push_back({std::string("This card shows the trump suit, ") + suitName(trump_) +
                         ". A trump beats any card of another suit. It lies under the stock and is the last card "
                         "drawn.",
                     kZoneTrump});
        t.push_back({"After each attack everyone draws back up to six cards from the stock, the attacker first and "
                     "the defender last. When it runs out, players who run out of cards are safe.",
                     kZoneStock});
        t.push_back({"Attacks are played here. The attacker leads a card at the next player, the defender. The "
                     "defender must beat it with a higher card of the same suit, or a trump. Beaten cards lie on "
                     "top of the cards they beat.",
                     kZoneTable});
        t.push_back({"Once the defender has beaten everything, the attackers may throw in more cards, but only of a "
                     "rank already on the table - up to six cards in all. If the defender beats them all, the cards "
                     "go to the discards and the defender attacks next." +
                         std::string(transfers() ? " In this passing game the defender may also pass the attack on, by "
                                                   "adding a card of the same rank before beating anything."
                                                 : ""),
                     kZoneDiscard});
        t.push_back({"If the defender can't or won't beat a card, they take every card on the table into their hand, "
                     "and miss their turn to attack.",
                     kZoneOpponent + (viewer + 1) % n});
        t.push_back({"The trump suit, the stock and who attacks whom are here.", kPointSidebar});
        t.push_back({"Every move is written here, newest at the bottom.", kPointLog});
        t.push_back({"Attacking, click a card to play it. Defending, click your card and then the card it beats. "
                     "This line always says what to do now.",
                     kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        if (seat != turn_) return "Waiting for " + seatName(turn_) + ".";
        const std::string trumps = std::string(suitName(trump_));
        if (seat != defender_) {
            if (table_.empty())
                return "You attack " + seatName(defender_) +
                       ": lead any card. Low cards that aren't trumps are best to lead - keep your " + trumps +
                       " for defending. A card you hold two of is good too, since you can throw in the second.";
            bool any = false;
            for (Card c : hand(seat)) any = any || mayThrow(seat, c);
            const std::string what = taking_ ? seatName(defender_) + " is taking the cards. You may give them more: "
                                             : seatName(defender_) + " has beaten everything so far. You may throw in ";
            if (!any) return what + "only cards of a rank on the table, and you have none (or the table is full). Press Done.";
            return what + "a card of a rank already on the table (the bright ones), or press Done. Throwing in low "
                          "cards is good; keep trumps unless the stock is gone.";
        }
        std::string t = seatName(attacker_) + " is attacking you. Beat each card with a higher card of its suit, or "
                        "with a " + std::string(suitName(trump_)).substr(0, trumps.size() - 1) +
                        " (trumps beat other suits; a trump only falls to a higher trump). Click your card, then the "
                        "card it beats. ";
        bool any = false;
        for (const Action& a : legalActions(seat)) any = any || a.type == kBeat;
        if (transfers() && beatenCount() == 0) {
            bool tr = false;
            for (Card c : hand(seat)) tr = tr || mayTransfer(c);
            if (tr) t += "You may also pass the attack on to the next player with a card of the same rank: click it, "
                         "then press Pass it on. ";
        }
        if (!any) return t + "Nothing in your hand beats what is left, so press Take: you pick up all the cards.";
        return t + "Or press Take to pick up all the cards - sometimes better than spending a high trump early.";
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        if (phase_ != kPlaying) return {};
        if (level >= 3) return searchAction(seat, rng);
        if (level <= 1) return beginnerAction(seat, rng);
        return normalAction(seat);
    }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc;
        const int n = seats();
        const bool seated = viewer >= 0 && viewer < n;
        std::vector<int> counts(static_cast<size_t>(n));
        std::vector<std::string> line2(static_cast<size_t>(n));
        for (int s = 0; s < n; ++s) {
            const size_t k = hand(s).size();
            counts[static_cast<size_t>(s)] = static_cast<int>(k);
            std::string l;
            if (phase_ == kOver || isOut(s)) l = s == lastFool_ ? "the fool!" : "safe";
            else l = countOf(static_cast<long long>(k), "card");
            if (phase_ == kPlaying && s == attacker_) l += " - attacking";
            if (phase_ == kPlaying && s == defender_) l += taking_ ? " - taking" : " - defending";
            // Only once it has happened, to keep the plates short.
            if (dealsLimit() > 1 && losses_[static_cast<size_t>(s)] > 0)
                l += "   fool " + foolTimes(losses_[static_cast<size_t>(s)]);
            line2[static_cast<size_t>(s)] = l;
        }
        addTable(sc, viewer, n, counts, line2, waitingOn());

        const bool myTurn = seated && phase_ == kPlaying && viewer == turn_;
        const bool defending = myTurn && viewer == defender_;

        // The piles sit low on the left, clear of a left seat's hand. Each
        // keeps an outline when empty, so no label floats on bare felt, and
        // the trump suit stays named once its card is drawn.
        constexpr float kPilesY = 465;
        Zone stock;
        stock.id = kZoneStock;
        stock.lay = Lay::Pile;
        stock.x = 24;
        stock.y = kPilesY;
        stock.showEmpty = true;
        const int under = stock_.empty() ? 0 : static_cast<int>(stock_.size()) - 1; // the trump card shows apart
        if (under > 0) stock.cards.push_back(SceneCard{kNoCard, false});
        stock.count = under;
        stock.label = stock_.empty() ? "No stock" : "Stock";
        sc.zones.push_back(stock);

        Zone tz;
        tz.id = kZoneTrump;
        tz.lay = Lay::Pile;
        tz.x = 124;
        tz.y = kPilesY;
        tz.showEmpty = true;
        if (!stock_.empty()) tz.cards.push_back(SceneCard{stock_[0], true});
        tz.label = std::string("Trumps: ") + suitName(trump_);
        sc.zones.push_back(tz);

        Zone disc;
        disc.id = kZoneDiscard;
        disc.lay = Lay::Pile;
        disc.x = 224;
        disc.y = kPilesY;
        disc.showEmpty = true;
        if (discards_ > 0) disc.cards.push_back(SceneCard{kNoCard, false});
        disc.count = discards_;
        disc.label = "Beaten off";
        sc.zones.push_back(disc);

        const auto chosen = seated ? selectedCards(sel, kZoneHand, shownHand(viewer)) : std::vector<Card>{};
        const Card picked = chosen.size() == 1 ? chosen[0] : kNoCard;
        const int k = std::max(1, static_cast<int>(table_.size()));
        const float step = kCardW + 16;
        for (int i = 0; i < k; ++i) {
            Zone z;
            z.id = kZoneTable + i;
            z.lay = Lay::Column;
            z.x = kScreenW / 2 - (k * step - 16) / 2 + static_cast<float>(i) * step;
            z.y = 215;
            if (i < static_cast<int>(table_.size())) {
                const auto& pr = table_[static_cast<size_t>(i)];
                z.cards.push_back(SceneCard{pr.first, true, false, false, pr.first == lastCard_});
                if (pr.second != kNoCard) z.cards.push_back(SceneCard{pr.second, true, false, false, pr.second == lastCard_});
                z.target = defending && pr.second == kNoCard && picked != kNoCard && beats(picked, pr.first);
            } else {
                z.showEmpty = true;
                z.label = "The attack";
            }
            sc.zones.push_back(z);
        }

        if (seated) {
            const auto shown = shownHand(viewer);
            std::function<bool(Card)> ok;
            if (myTurn) {
                std::vector<Card> useful;
                for (const Action& a : legalActions(viewer)) {
                    if (a.type == kAttack || a.type == kTransfer) useful.push_back(a.args[0]);
                    if (a.type == kBeat) useful.push_back(a.args[1]);
                }
                ok = [useful](Card c) { return hasCard(useful, c); };
            }
            sc.zones.push_back(handZone(shown, ok, sel));
        }

        if (phase_ == kPlaying) {
            if (myTurn && defending) {
                const bool tr = picked != kNoCard && mayTransfer(picked);
                if (picked != kNoCard && !tr) sc.prompt = "Now click the card your " + cardName(picked) + " beats, or choose another.";
                else if (tr) sc.prompt = "Click the card it beats, or press Pass it on.";
                else sc.prompt = "Defend: click a card to beat with, or press Take.";
                sc.buttons.push_back({kBtnTake, "Take", true});
                if (transfers()) sc.buttons.push_back({kBtnTransfer, "Pass it on", tr});
            } else if (myTurn) {
                if (table_.empty()) sc.prompt = "Attack " + seatName(defender_) + ": click a card to lead.";
                else if (taking_) sc.prompt = seatName(defender_) + " is taking: give more cards of these ranks, or press Done.";
                else sc.prompt = "Throw in a card of a rank on the table, or press Done.";
                if (!table_.empty()) sc.buttons.push_back({kBtnDone, "Done", true});
            } else {
                sc.prompt = "Waiting for " + seatName(turn_) + (turn_ == defender_ ? " to defend." : ".");
            }
        } else {
            sc.prompt = resultText();
        }

        sc.sidebar.push_back(std::string("Trumps: ") + suitName(trump_) +
                             (stock_.empty() ? "" : "  (" + shedding::rankWord(rankOf(stock_[0])) + " under the stock)"));
        sc.sidebar.push_back("Stock: " + std::to_string(stock_.size()) + (stock_.size() == 1 ? " card" : " cards"));
        if (phase_ == kPlaying) {
            sc.sidebar.push_back(seatName(attacker_) + " attacks " + seatName(defender_));
            sc.sidebar.push_back("Cards in this attack: " + std::to_string(table_.size()) + " of " + std::to_string(limit_));
        }
        sc.sidebar.push_back(std::string("Variant: ") + (transfers() ? "passing on" : "throw-in"));
        if (dealsLimit() > 1) sc.sidebar.push_back("Deal " + std::to_string(dealNo_) + " of " + std::to_string(dealsLimit()));
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer < 0 || viewer >= seats() || phase_ != kPlaying || viewer != turn_) return r;
        const auto shown = shownHand(viewer);
        auto act = [&](const Action& a) {
            if (isLegal(a)) {
                r.act = true;
                r.action = a;
                sel.clear();
            }
        };
        const auto chosen = selectedCards(sel, kZoneHand, shown);
        const Card picked = chosen.size() == 1 ? chosen[0] : kNoCard;
        if (p.kind == Pick::ButtonPick) {
            if (p.button == kBtnTake) act({kTake, viewer, {}});
            else if (p.button == kBtnDone) act({kDone, viewer, {}});
            else if (p.button == kBtnTransfer && picked != kNoCard) act({kTransfer, viewer, {picked}});
            return r;
        }
        const int pair = p.zone - kZoneTable;
        if (pair >= 0 && pair < static_cast<int>(table_.size())) {
            if (viewer == defender_ && picked != kNoCard) act({kBeat, viewer, {pair, picked}});
            return r;
        }
        if (p.kind != Pick::CardPick || p.zone != kZoneHand || p.index < 0 || p.index >= static_cast<int>(shown.size()))
            return r;
        const Card c = shown[static_cast<size_t>(p.index)];
        if (viewer != defender_) {
            act({kAttack, viewer, {c}});
            return r;
        }
        // Defending: choose the card; if it can only go one place, it goes there.
        const bool again = picked == c;
        sel.clear();
        if (again) return r;
        sel.push_back(p);
        int only = -1, places = 0;
        for (int i = 0; i < static_cast<int>(table_.size()); ++i)
            if (table_[static_cast<size_t>(i)].second == kNoCard && beats(c, table_[static_cast<size_t>(i)].first)) only = i, ++places;
        if (places == 1 && unbeatenCount() == 1 && !mayTransfer(c)) act({kBeat, viewer, {only, c}});
        return r;
    }

protected:
    void doApply(const Action& a) override {
        switch (a.type) {
        case kAttack: {
            const Card c = a.args[0];
            play(a.seat, c);
            table_.push_back({c, kNoCard});
            lastCard_ = c;
            if (table_.size() == 1) note(seatName(a.seat) + " attacks " + seatName(defender_) + " with the " + cardName(c) + ".");
            else if (taking_) note(seatName(a.seat) + " gives " + seatName(defender_) + " the " + cardName(c) + " as well.");
            else note(seatName(a.seat) + " throws in the " + cardName(c) + ".");
            if (taking_) {
                if (!canThrow(a.seat)) nextThrower(throwPos_ + 1);
            } else {
                turn_ = defender_;
            }
            return;
        }
        case kDone:
            note(seatName(a.seat) + (taking_ ? " gives no more." : " is done."));
            nextThrower(throwPos_ + 1);
            return;
        case kBeat: {
            const int i = a.args[0];
            const Card c = a.args[1];
            play(a.seat, c);
            table_[static_cast<size_t>(i)].second = c;
            lastCard_ = c;
            note(seatName(a.seat) + " beats the " + cardName(table_[static_cast<size_t>(i)].first) + " with the " + cardName(c) + ".");
            if (unbeatenCount() == 0) nextThrower(0);
            return;
        }
        case kTake:
            taking_ = true;
            note(seatName(a.seat) + " takes the cards.");
            nextThrower(0);
            return;
        case kTransfer: {
            const Card c = a.args[0];
            const int next = nextHolder(defender_);
            play(a.seat, c);
            table_.push_back({c, kNoCard});
            lastCard_ = c;
            note(seatName(a.seat) + " passes the attack on to " + seatName(next) + " with the " + cardName(c) + ".");
            attacker_ = defender_;
            defender_ = next;
            limit_ = std::min(cap(), static_cast<int>(hand(next).size()));
            turn_ = defender_;
            return;
        }
        }
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // Unknown: the other hands except the cards known to be there (picked
        // up from the table, or the trump card drawn), and the stock but for
        // its face-up trump card at the bottom.
        std::vector<Card*> slots;
        for (int s = 0; s < seats(); ++s) {
            if (s == seat) continue;
            std::vector<Card> keep = known_[static_cast<size_t>(s)];
            for (Card& c : hands_[static_cast<size_t>(s)]) {
                auto it = std::find(keep.begin(), keep.end(), c);
                if (it != keep.end()) {
                    keep.erase(it);
                    continue;
                }
                slots.push_back(&c);
            }
        }
        for (size_t i = 1; i < stock_.size(); ++i) slots.push_back(&stock_[i]);
        shuffleSlots(slots, rng);
    }

private:
    std::vector<std::vector<Card>> hands_, known_;
    std::vector<Card> stock_;                // top is last; [0] the trump card
    std::vector<std::pair<Card, Card>> table_; // attack card, the card beating it (kNoCard: not yet)
    std::vector<int> losses_, out_, lastOrder_;
    Card trumpCard_ = kNoCard, lastCard_ = kNoCard;
    int trump_ = kHearts;
    int discards_ = 0;
    int dealNo_ = 0, dealer_ = 0;
    int attacker_ = 0, origAttacker_ = 0, defender_ = 1, limit_ = 6, turn_ = 0, throwPos_ = 0;
    int lastFool_ = -1;
    bool taking_ = false, firstBout_ = true;
    Phase phase_ = kPlaying;
    bool quiet_ = false;

    bool transfers() const { return setup_.opt(kOptVariant) == 1; }
    bool neighboursOnly() const { return setup_.opt(kOptThrowIn) == 1; }
    // "once", "twice", "3 times".
    static std::string foolTimes(int l) { return l == 1 ? "once" : l == 2 ? "twice" : countOf(l, "time"); }
    int dealsLimit() const {
        const int o = std::clamp(setup_.opt(kOptDeals), 0, 2);
        return o == 0 ? 1 : o == 1 ? 3 : 5;
    }
    int cap() const { return firstBout_ && setup_.opt(kOptFirstBout) == 1 ? 5 : 6; }

    void note(const std::string& t, int seat = -1) {
        if (!quiet_) say(t, seat);
    }

    const std::vector<Card>& hand(int s) const { return hands_[static_cast<size_t>(s)]; }
    std::vector<Card> shownHand(int s) const {
        int order[4], k = 0;
        const int alt[4] = {kClubs, kDiamonds, kSpades, kHearts};
        for (int x : alt)
            if (x != trump_) order[k++] = x;
        order[3] = trump_; // trumps at the right
        return sortedBySuits(hand(s), order);
    }

    // Strength for the computer players: trumps above every other suit.
    int value(Card c) const { return rankOf(c) + (suitOf(c) == trump_ ? 9 : 0); }
    bool beats(Card c, Card target) const {
        if (c < 0 || c >= 52) return false;
        if (suitOf(c) == suitOf(target)) return rankOf(c) > rankOf(target);
        return suitOf(c) == trump_;
    }
    int unbeatenCount() const {
        int k = 0;
        for (const auto& p : table_) k += p.second == kNoCard;
        return k;
    }
    int beatenCount() const { return static_cast<int>(table_.size()) - unbeatenCount(); }
    bool rankOnTable(int r) const {
        for (const auto& p : table_)
            if (rankOf(p.first) == r || (p.second != kNoCard && rankOf(p.second) == r)) return true;
        return false;
    }
    // May this seat add card c to the attack now (it is that seat's turn)?
    bool mayThrow(int seat, Card c) const {
        if (seat == defender_ || !hasCard(hand(seat), c)) return false;
        if (table_.empty()) return seat == attacker_;
        return static_cast<int>(table_.size()) < limit_ && rankOnTable(rankOf(c));
    }
    bool canThrow(int seat) const {
        if (static_cast<int>(table_.size()) >= limit_) return false;
        for (Card c : hand(seat))
            if (rankOnTable(rankOf(c))) return true;
        return false;
    }
    bool mayTransfer(Card c) const {
        if (!transfers() || taking_ || table_.empty() || beatenCount() > 0) return false;
        if (!hasCard(hand(defender_), c) || rankOf(c) != rankOf(table_[0].first)) return false;
        const int next = nextHolder(defender_);
        const int need = static_cast<int>(table_.size()) + 1;
        return next != defender_ && need <= 6 && static_cast<int>(hand(next).size()) >= need;
    }

    void play(int seat, Card c) {
        removeCards(hands_[static_cast<size_t>(seat)], {c});
        auto& k = known_[static_cast<size_t>(seat)];
        auto it = std::find(k.begin(), k.end(), c);
        if (it != k.end()) k.erase(it);
    }

    int nextHolder(int s) const {
        const int n = seats();
        for (int i = 1; i < n; ++i) {
            const int t = (s + i) % n;
            if (!hand(t).empty()) return t;
        }
        return s;
    }
    bool isOut(int s) const { return std::find(out_.begin(), out_.end(), s) != out_.end(); }

public:
    bool seatOut(int s) const override { return dealNo_ >= dealsLimit() && isOut(s); } // safe in the last deal

private:
    int lastPlace(int s) const {
        for (size_t i = 0; i < lastOrder_.size(); ++i)
            if (lastOrder_[i] == s) return static_cast<int>(i);
        return s;
    }

    // Who may throw in, in order: the main attacker first, then the others
    // round to the left from the defender.
    std::vector<int> throwers() const {
        std::vector<int> t{attacker_};
        const int n = seats();
        for (int i = 1; i < n; ++i) {
            const int s = (defender_ + i) % n;
            if (s == attacker_ || s == defender_ || hand(s).empty()) continue;
            if (neighboursOnly() && s != nextHolder(defender_)) continue;
            t.push_back(s);
        }
        return t;
    }
    // The turn goes to the first thrower from position `from` with a card to
    // throw in; when nobody has, the bout ends.
    void nextThrower(int from) {
        const auto t = throwers();
        for (int i = from; i < static_cast<int>(t.size()); ++i)
            if (canThrow(t[static_cast<size_t>(i)])) {
                throwPos_ = i;
                turn_ = t[static_cast<size_t>(i)];
                return;
            }
        endBout();
    }

    void startBout(int attacker) {
        table_.clear();
        taking_ = false;
        attacker_ = origAttacker_ = attacker;
        defender_ = nextHolder(attacker);
        limit_ = std::min(cap(), static_cast<int>(hand(defender_).size()));
        turn_ = attacker_;
        throwPos_ = 0;
        lastCard_ = kNoCard;
    }

    void draw(int s) {
        auto& h = hands_[static_cast<size_t>(s)];
        std::vector<Card> got;
        while (static_cast<int>(h.size()) < kHandSize && !stock_.empty()) {
            const Card c = stock_.back();
            stock_.pop_back();
            if (stock_.empty()) known_[static_cast<size_t>(s)].push_back(c); // the face-up trump card
            h.push_back(c);
            got.push_back(c);
        }
        if (got.empty()) return;
        note(seatName(s) + " draws " + (got.size() == 1 ? "a card" : std::to_string(got.size()) + " cards") +
             (stock_.empty() ? " - the stock is used up." : "."));
        note("You draw " + listCards(got) + ".", s);
    }

    void endBout() {
        const int n = seats();
        const int def = defender_;
        int next;
        if (taking_) {
            std::vector<Card> all;
            for (const auto& p : table_) {
                all.push_back(p.first);
                if (p.second != kNoCard) all.push_back(p.second);
            }
            for (Card c : all) {
                hands_[static_cast<size_t>(def)].push_back(c);
                known_[static_cast<size_t>(def)].push_back(c);
            }
            note(seatName(def) + " picks up " + countOf(static_cast<long long>(all.size()), "card") + ".");
            next = -1; // the player left of the defender
        } else {
            discards_ += 2 * static_cast<int>(table_.size());
            note("The attack is beaten off.");
            next = def;
        }
        table_.clear();
        firstBout_ = false;
        // Refill: the attackers in order from the first one, the defender last.
        for (int i = 0; i < n; ++i) {
            const int s = (origAttacker_ + i) % n;
            if (s != def) draw(s);
        }
        draw(def);
        if (stock_.empty())
            for (int i = 0; i < n; ++i) {
                const int s = (def + 1 + i) % n;
                if (hand(s).empty() && !isOut(s)) {
                    out_.push_back(s);
                    note(seatName(s) + " has no cards left and is safe.");
                }
            }
        int holding = 0, last = -1;
        for (int s = 0; s < n; ++s)
            if (!hand(s).empty()) ++holding, last = s;
        if (holding <= 1) {
            endDeal(last);
            return;
        }
        if (next < 0 || hand(next).empty()) next = nextHolder(def);
        note(seatName(next) + " attacks " + seatName(nextHolder(next)) + " next.");
        startBout(next);
    }

    void startDeal() {
        const int n = seats();
        ++dealNo_;
        out_.clear();
        table_.clear();
        discards_ = 0;
        firstBout_ = true;
        lastFool_ = -1;
        std::vector<Card> deck;
        for (Card c : makeDeck())
            if (rankOf(c) >= 6) deck.push_back(c);
        rng_.shuffle(deck);
        hands_.assign(static_cast<size_t>(n), {});
        known_.assign(static_cast<size_t>(n), {});
        size_t k = 0;
        for (int round = 0; round < kHandSize; ++round)
            for (int i = 1; i <= n; ++i) hands_[static_cast<size_t>((dealer_ + i) % n)].push_back(deck[k++]);
        stock_.clear();
        if (k < deck.size()) {
            trumpCard_ = deck[k++];
            stock_.push_back(trumpCard_);
            for (; k < deck.size(); ++k) stock_.push_back(deck[k]);
        } else {
            // Six players: no stock; the dealer's last card is turned up for
            // trumps and stays in their hand.
            trumpCard_ = hands_[static_cast<size_t>(dealer_)].back();
            known_[static_cast<size_t>(dealer_)].push_back(trumpCard_);
        }
        trump_ = suitOf(trumpCard_);
        note((dealsLimit() > 1 ? "Deal " + std::to_string(dealNo_) + ": " : std::string()) + seatName(dealer_) +
             " deals. The " + cardName(trumpCard_) + " is turned up: " + suitName(trump_) + " are trumps.");
        // The first deal: the lowest trump leads. Later: the dealer's left.
        int first = (dealer_ + 1) % n;
        if (dealNo_ == 1) {
            int low = 99;
            for (int s = 0; s < n; ++s)
                for (Card c : hand(s))
                    if (suitOf(c) == trump_ && rankOf(c) < low) low = rankOf(c), first = s;
            if (low < 99) {
                note(seatName(first) + " has the lowest trump, the " + cardName(makeCard(trump_, low)) + ", and attacks first.");
                known_[static_cast<size_t>(first)].push_back(makeCard(trump_, low));
            }
        }
        phase_ = kPlaying;
        startBout(first);
    }

    void endDeal(int fool) {
        const int n = seats();
        lastFool_ = fool;
        std::ostringstream sum;
        sum << (dealsLimit() > 1 ? "End of deal " + std::to_string(dealNo_) : std::string("End of the deal")) << "\n\n";
        if (fool >= 0) {
            ++losses_[static_cast<size_t>(fool)];
            out_.push_back(fool);
            note(seatName(fool) + " is left holding cards: " + seatName(fool) + " is the durak!");
            sum << seatName(fool) << " is the durak - the fool!\n\n";
        } else {
            note("Nobody is left holding cards: this deal is a draw.");
            sum << "Nobody is left holding cards: a draw.\n\n";
        }
        for (int s = 0; s < n; ++s)
            if (!isOut(s)) out_.push_back(s);
        lastOrder_ = out_;
        for (size_t i = 0; i < out_.size(); ++i) {
            const int s = out_[i];
            sum << i + 1 << ". " << seatName(s) << (s == fool ? " - the fool" : " - safe");
            if (dealsLimit() > 1) {
                const int l = losses_[static_cast<size_t>(s)];
                sum << "   " << (l == 0 ? "never the fool" : "the fool " + foolTimes(l)) << " so far";
            }
            sum << "\n";
        }
        if (quiet_) { // a computer player's look-ahead stops at the end of the deal
            phase_ = kOver;
            return;
        }
        if (dealNo_ >= dealsLimit()) {
            phase_ = kOver;
            // One deal: the result is the line at the top already.
            if (dealsLimit() > 1) {
                sum << "\n" << resultText();
                note(resultText());
            }
            if (!quiet_) pause(sum.str());
            return;
        }
        if (!quiet_) pause(sum.str());
        if (fool >= 0) dealer_ = fool; // the fool deals next
        startDeal();
    }

    // ---- Computer players -----------------------------------------------------

    bool endgame() const { return stock_.empty(); }

    Action beginnerAction(int seat, tabletop::Rng& rng) const {
        const auto legal = legalActions(seat);
        if (seat == defender_) {
            std::vector<Action> beats;
            for (const Action& a : legal)
                if (a.type == kBeat) beats.push_back(a);
            if (beats.empty() || rng.below(8) == 0) return {kTake, seat, {}};
            return beats[static_cast<size_t>(rng.below(static_cast<int>(beats.size())))];
        }
        std::vector<Action> throws;
        for (const Action& a : legal)
            if (a.type == kAttack) throws.push_back(a);
        if (throws.empty() || (!table_.empty() && rng.below(2) == 0)) return {kDone, seat, {}};
        return throws[static_cast<size_t>(rng.below(static_cast<int>(throws.size())))];
    }

    // The cheapest way to beat every card still unbeaten: pairs (table index,
    // card), or empty if it can't be done. Highest attack cards first.
    std::vector<std::pair<int, Card>> plan(int seat) const {
        std::vector<int> open;
        for (int i = 0; i < static_cast<int>(table_.size()); ++i)
            if (table_[static_cast<size_t>(i)].second == kNoCard) open.push_back(i);
        std::stable_sort(open.begin(), open.end(), [&](int a, int b) {
            return value(table_[static_cast<size_t>(a)].first) > value(table_[static_cast<size_t>(b)].first);
        });
        std::vector<Card> h = hand(seat);
        std::vector<std::pair<int, Card>> out;
        for (int i : open) {
            Card best = kNoCard;
            for (Card c : h)
                if (beats(c, table_[static_cast<size_t>(i)].first) && (best == kNoCard || value(c) < value(best) ||
                                                                       (value(c) == value(best) && c < best)))
                    best = c;
            if (best == kNoCard) return {};
            removeCards(h, {best});
            out.push_back({i, best});
        }
        return out;
    }

    Action normalAction(int seat) const {
        const auto& h = hand(seat);
        if (seat == defender_) {
            // Pass it on with a cheap card of the same rank, when allowed.
            if (transfers()) {
                Card best = kNoCard;
                for (Card c : h)
                    if (mayTransfer(c) && (best == kNoCard || value(c) < value(best))) best = c;
                if (best != kNoCard && (suitOf(best) != trump_ || endgame())) return {kTransfer, seat, {best}};
            }
            const auto p = plan(seat);
            if (p.empty()) return {kTake, seat, {}};
            // Early on, don't spend high trumps on a small attack.
            int top = 0;
            for (const auto& [i, c] : p) top = std::max(top, value(c));
            if (!endgame() && stock_.size() > 6 && top >= 12 + 9 && table_.size() <= 2) return {kTake, seat, {}};
            return {kBeat, seat, {p[0].first, p[0].second}};
        }
        // Attacking or throwing in.
        auto shown = shownHand(seat);
        if (table_.empty()) {
            Card best = kNoCard;
            int bestScore = 1 << 30;
            for (Card c : shown) {
                int same = 0;
                for (Card d : h) same += d != c && rankOf(d) == rankOf(c) && suitOf(d) != trump_;
                const int sc = value(c) * 3 - same * 4;
                if (sc < bestScore) bestScore = sc, best = c;
            }
            return {kAttack, seat, {best}};
        }
        Card best = kNoCard;
        for (Card c : shown) {
            if (!mayThrow(seat, c)) continue;
            const bool trump = suitOf(c) == trump_;
            bool ok;
            if (taking_) ok = !trump && (endgame() || rankOf(c) <= 12);
            else ok = endgame() ? (!trump || h.size() <= 2) : !trump && rankOf(c) <= 11;
            if (ok && (best == kNoCard || value(c) < value(best))) best = c;
        }
        if (best != kNoCard) return {kAttack, seat, {best}};
        return {kDone, seat, {}};
    }

    void step(const Action& a) {
        if (isLegal(a)) doApply(a);
        else doApply(legalActions(turn_).back());
    }

    // How well this seat came out of the deal: safe beats the fool, and going
    // out earlier is a little better.
    int outcome(int seat) const {
        if (lastFool_ == seat) return 0;
        for (size_t i = 0; i < lastOrder_.size(); ++i)
            if (lastOrder_[i] == seat) return 100 + (seats() - static_cast<int>(i)) * 2;
        return 100;
    }

    // The Expert: each move tried against the same guesses at the hidden
    // cards, the rest of the deal played out by Normal players.
    Action searchAction(int seat, tabletop::Rng& rng) const {
        auto cands = legalActions(seat);
        // Beating the same card with equal-value cards is one choice.
        std::vector<Action> uniq;
        for (const Action& a : cands) {
            bool same = false;
            for (const Action& u : uniq)
                same = same || (u.type == a.type && u.type == kBeat && u.args[0] == a.args[0] &&
                                value(u.args[1]) == value(a.args[1]) && (suitOf(u.args[1]) == trump_) == (suitOf(a.args[1]) == trump_));
            if (!same) uniq.push_back(a);
        }
        if (uniq.size() == 1) return uniq[0];
        // Early on the guesses are too loose to help: play as Normal, and
        // look ahead once the stock is nearly gone.
        if (static_cast<int>(stock_.size()) > kSearchStock) return normalAction(seat);
        Durak base(*this);
        base.log_.clear();
        base.history_.clear();
        base.quiet_ = true;
        const int sims = std::max(6, 60 / static_cast<int>(uniq.size()));
        std::vector<Durak> deals;
        for (int k = 0; k < sims; ++k) {
            deals.push_back(base);
            deals.back().hideFrom(seat, rng);
        }
        Action best = uniq[0];
        long long bestValue = -(1LL << 60);
        for (const Action& a : uniq) {
            long long total = 0;
            for (const Durak& deal : deals) {
                Durak sim(deal);
                sim.step(a);
                int guard = 0;
                while (sim.phase_ == kPlaying && ++guard < 500) sim.step(sim.normalAction(sim.turn_));
                total += sim.phase_ == kOver ? sim.outcome(seat) : 50;
            }
            if (total > bestValue) best = a, bestValue = total;
        }
        return best;
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Durak>(s); }

} // namespace

namespace beatlay {
std::unique_ptr<Match> durakAt(const Setup& s, const DurakPosition& p) { return std::make_unique<Durak>(s, p); }
} // namespace beatlay

const GameInfo& durakInfo() {
    static const GameInfo info{
        "durak",
        "Durak",
        "Shedding",
        "Fight off every attack; the last one holding cards is the fool.",
        2,
        6,
        3,
        false,
        {
            {"variant", "Game", "Throw-in only, or the defender may also pass the attack on.",
             {"Podkidnoy (throw-in)", "Perevodnoy (passing on)"}, 0},
            {"throwin", "Who throws in", "Which players may add cards to an attack.",
             {"Everyone but the defender", "The defender's two neighbours"}, 0},
            {"firstbout", "First attack", "The most cards in the first attack of each deal.", {"Six", "Five"}, 0},
            {"deals", "Game length", "How many deals; whoever is the fool least often wins.",
             {"1 deal", "3 deals", "5 deals"}, 0},
        },
        &create,
        4, // you hold the lowest trump and attack first
    };
    return info;
}

} // namespace ct
