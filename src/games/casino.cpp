// Casino (docs/rules/casino.md): 2-4 players (four as partners) capture
// cards from the table by pairing and by sums, and make builds to capture
// next turn. Royal Casino, with values for the court cards, is an option.
#include <algorithm>
#include <sstream>

#include "cards/table.hpp"
#include "families/familygames/familygames.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using family::cardCount;
using family::listCards;

enum Opt { kOptVariant, kOptSweeps, kOptTarget, kOptPartners };
enum ActType { kTrail = 0, kCapture = 1, kBuild = 2 };
enum Phase { kPlaying, kOver };
enum ZoneId { kZoneStock = 1, kZoneItem = 100 }; // kZoneItem + index on the table
enum ButtonId { kBtnTake = 1, kBtnTrail = 2, kBtnBuild = 10 }; // kBtnBuild + value

constexpr int kMaxItemZones = 99;

// A loose card (owner -1) or a build (owner: the last player to add to it).
struct Item {
    std::vector<Card> cards;
    int value = 0;  // a build's capturing number; a loose card's value (0: a court card in Casino)
    int owner = -1;
    bool build() const { return owner >= 0; }
};

// What a card is worth to the computer players, in thousandths of a point.
int worth(Card c) {
    int w = 110;
    if (suitOf(c) == kSpades) w += 45;
    if (rankOf(c) == kAce) w += 1000;
    if (c == makeCard(kDiamonds, 10)) w += 2000;
    if (c == makeCard(kSpades, 2)) w += 1000;
    return w;
}

// Can `vals` be split into groups that each add up to v? (Every value > 0.)
bool splits(std::vector<int> vals, int v) {
    if (vals.empty()) return true;
    int sum = 0;
    for (int x : vals) {
        if (x <= 0 || x > v) return false;
        sum += x;
    }
    if (sum % v) return false;
    std::sort(vals.rbegin(), vals.rend());
    const int n = static_cast<int>(vals.size());
    std::vector<bool> used(static_cast<size_t>(n), false);
    // Fill one group at a time, always starting with the largest unused value.
    struct Rec {
        std::vector<int>& vals;
        std::vector<bool>& used;
        int v, n;
        bool group(int start, int left, int remaining) {
            if (left == 0) return fill(remaining - 1);
            for (int j = start; j < n; ++j) {
                if (used[static_cast<size_t>(j)] || vals[static_cast<size_t>(j)] > left) continue;
                if (j > start && vals[static_cast<size_t>(j)] == vals[static_cast<size_t>(j - 1)] && !used[static_cast<size_t>(j - 1)])
                    continue; // same value tried already
                used[static_cast<size_t>(j)] = true;
                if (group(j + 1, left - vals[static_cast<size_t>(j)], remaining)) return true;
                used[static_cast<size_t>(j)] = false;
            }
            return false;
        }
        bool fill(int remaining) {
            if (remaining == 0) return true;
            int first = 0;
            while (used[static_cast<size_t>(first)]) ++first;
            used[static_cast<size_t>(first)] = true;
            if (group(first + 1, v - vals[static_cast<size_t>(first)], remaining)) return true;
            used[static_cast<size_t>(first)] = false;
            return false;
        }
    } r{vals, used, v, n};
    return r.fill(sum / v);
}

class Casino : public Match {
public:
    explicit Casino(const Setup& s) : Match(s) {
        reset();
        dealer_ = seats() - 1;
        startDeal();
    }
    Casino(const Setup& s, const family::Position& p) : Match(s) {
        reset();
        dealer_ = seats() - 1;
        hands_ = p.hands;
        hands_.resize(static_cast<size_t>(seats()));
        for (Card c : p.table) table_.push_back(loose(c));
        stock_ = p.stock;
        turn_ = p.turn;
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Casino>(*this); }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        if (phase_ == kOver) return {};
        return {turn_};
    }

    bool isLegal(const Action& a) const override {
        if (phase_ != kPlaying || a.seat != turn_ || a.args.empty()) return false;
        const Card c = a.args[0];
        if (!hasCard(hand(a.seat), c)) return false;
        switch (a.type) {
        case kTrail:
            return a.args.size() == 1 && trailOk(a.seat);
        case kCapture: {
            std::vector<int> idx;
            if (!itemsOf(a.args, 1, idx)) return false;
            return captureOk(c, idx) && keepsPromises(a.seat, c, idx, 0);
        }
        case kBuild: {
            if (a.args.size() < 3) return false;
            std::vector<int> idx;
            if (!itemsOf(a.args, 2, idx)) return false;
            return buildOk(a.seat, c, a.args[1], idx) && keepsPromises(a.seat, c, idx, a.args[1]);
        }
        default:
            return false;
        }
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (phase_ != kPlaying || seat != turn_) return v;
        for (Card c : hand(seat)) {
            if (trailOk(seat)) v.push_back({kTrail, seat, {c}});
            for (auto& a : captures(seat, c)) v.push_back(a);
            for (auto& a : builds(seat, c)) v.push_back(a);
        }
        return v;
    }

    std::vector<int> standings() const override {
        std::vector<int> order(static_cast<size_t>(seats()));
        for (int s = 0; s < seats(); ++s) order[static_cast<size_t>(s)] = s;
        std::stable_sort(order.begin(), order.end(),
                         [&](int a, int b) { return score_[side(a)] > score_[side(b)]; });
        return order;
    }

    std::vector<int> winners() const override {
        const auto st = standings();
        std::vector<int> w;
        for (int s : st)
            if (score_[side(s)] == score_[side(st[0])]) w.push_back(s);
        return w;
    }

    std::string resultText() const override {
        const auto w = winners();
        const int top = score_[side(w[0])];
        const std::string pts = countOf(top, "point");
        // Why it ended: the winner reached the target (a tie at the top plays on).
        const std::string reach = target() > 0 ? " reach" + std::string(w.size() == 1 ? "es " : " ") + std::to_string(target()) + " and" : "";
        if (partners() && w.size() == 2) return family::listNames(*this, w) + reach + " win with " + pts + "!";
        if (w.size() > 1) return family::listNames(*this, w) + " tie with " + pts + "!";
        return seatName(w[0]) + reach + " wins with " + pts + "!";
    }

    // The result box: each player's points, or each partnership's.
    std::string resultScore(int s) const override { return countOf(score_[side(s)], "point"); }
    std::vector<ResultLine> resultLines() const override {
        if (!partners()) return Match::resultLines();
        std::vector<std::pair<std::vector<int>, std::string>> rows;
        for (int s : standings())
            if (s < 2) rows.push_back({{s, s + 2}, resultScore(s)});
        return resultSides(rows);
    }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int v = viewer < 0 ? 0 : viewer;
        std::vector<TutorialNote> t;
        t.push_back({std::string("Welcome to ") + (royal() ? "Royal Casino" : "Casino") +
                         ". You play one card a turn, to capture cards from the table. Points come from the cards "
                         "you take: the most cards, the most spades, each Ace, the 10 of Diamonds (Big Casino) and the 2 "
                         "of Spades (Little Casino). " + (target() > 0 ? "The first to " + std::to_string(target()) + " points wins." : "One deal decides it."),
                     kPointNothing});
        t.push_back({"These are your cards: four at a time.", kZoneHand});
        if (!table_.empty())
            t.push_back({std::string("The table. A card from your hand captures a table card of the same rank, and any "
                                     "cards that add up to it: a 9 takes a 9, or a 5 and a 4.") +
                             (royal() ? " Jacks count 11, Queens 12, Kings 13, and Aces 1 or 14."
                                      : " Aces count 1; Jacks, Queens and Kings only take one card of the same rank."),
                         kZoneItem});
        t.push_back({"You can also BUILD: put a card on table cards to make a total you hold a card for - put a 3 on a "
                     "5 when you hold an 8, then take the build of 8 next turn. Anyone holding an 8 may take it first!",
                     kPointButtons});
        t.push_back({"If you can't (or don't want to) capture or build, TRAIL: put the card face up on the table. "
                     "You may not trail while you own a build.",
                     kPointButtons});
        t.push_back({"The rest of the pack. When everyone has played their four cards, four more are dealt. After "
                     "the last cards, whoever captured last takes what is left on the table.",
                     kZoneStock});
        t.push_back({"The other players. " + std::string(partners() ? "You play with the player opposite as partners. " : "") +
                         "Their plates show their points and how many cards they have taken.",
                     kZoneOpponent + (v + 1) % seats()});
        t.push_back({"The score, and what each side has taken so far, are here.", kPointSidebar});
        t.push_back({"To play: click a card in your hand, click the table cards you want, then press Take or Build. "
                     "Take with no table cards picked takes as much as that card can.",
                     kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        if (seat != turn_) return "Waiting for " + seatName(turn_) + ".";
        std::string t;
        for (const Item& it : table_)
            if (it.owner == seat)
                t += "You own the build of " + std::to_string(it.value) + ", so you may not trail, and you must keep a card to take it. ";
        // The best capture each card can make, in words.
        std::string caps;
        for (Card c : sortedHand(hand(seat))) {
            const auto cs = captures(seat, c);
            if (cs.empty()) continue;
            size_t best = 0, most = 0;
            for (size_t i = 0; i < cs.size(); ++i) {
                const size_t k = cs[i].args.size();
                if (k > most) most = k, best = i;
            }
            std::vector<Card> took;
            for (size_t k = 1; k < cs[best].args.size(); ++k)
                for (const Item& it : table_)
                    if (it.cards[0] == cs[best].args[k]) took.insert(took.end(), it.cards.begin(), it.cards.end());
            caps += "Your " + cardName(c) + " can take " + listCards(took) + ". ";
        }
        if (!caps.empty()) t += caps;
        else t += "None of your cards can capture anything now. ";
        bool canBuild = false;
        for (Card c : hand(seat)) canBuild = canBuild || !builds(seat, c).empty();
        if (canBuild) t += "You could also build: pick a card and table cards that add up to a card you hold, and press Build. ";
        if (trailOk(seat)) t += "Or trail a card you don't need, such as a low card that isn't a spade.";
        return t;
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        const auto legal = legalActions(seat);
        if (legal.empty()) return {};
        if (level <= 1) {
            // Takes something now and then, otherwise plays anything.
            std::vector<Action> caps;
            for (const Action& a : legal)
                if (a.type == kCapture) caps.push_back(a);
            if (!caps.empty() && rng.below(3) > 0) return caps[static_cast<size_t>(rng.below(static_cast<int>(caps.size())))];
            return legal[static_cast<size_t>(rng.below(static_cast<int>(legal.size())))];
        }
        std::vector<std::pair<long long, size_t>> scored;
        for (size_t i = 0; i < legal.size(); ++i) scored.push_back({evaluate(legal[i]), i});
        std::stable_sort(scored.begin(), scored.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        if (level == 2) return legal[scored[0].second];
        // Expert: also count what the next opponent can take after the move,
        // over a few guesses at the cards it can't see.
        const size_t keep = std::min<size_t>(scored.size(), 12);
        long long best = -(1LL << 40);
        size_t bestI = scored[0].second;
        for (size_t k = 0; k < keep; ++k) {
            const Action& a = legal[scored[k].second];
            long long reply = 0;
            const int samples = 3;
            for (int smp = 0; smp < samples; ++smp) {
                auto copy = std::make_unique<Casino>(*this);
                copy->hideFrom(seat, rng);
                copy->doApplyQuiet(a);
                if (copy->phase_ == kPlaying && copy->turn_ != seat && side(copy->turn_) != side(seat))
                    reply += copy->bestTake(copy->turn_);
            }
            const long long sc = scored[k].first - reply * 9 / (10 * samples);
            if (sc > best) best = sc, bestI = scored[k].second;
        }
        return legal[bestI];
    }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc;
        const int n = seats();
        const bool seated = viewer >= 0 && viewer < n;
        std::vector<int> counts(static_cast<size_t>(n));
        std::vector<std::string> line2(static_cast<size_t>(n));
        for (int s = 0; s < n; ++s) {
            counts[static_cast<size_t>(s)] = static_cast<int>(hand(s).size());
            line2[static_cast<size_t>(s)] = countOf(score_[side(s)], "point") + ", took " +
                                            std::to_string(taken_[side(s)].size()) + (s == dealer_ ? "  (dealer)" : "");
        }
        addTable(sc, viewer, n, counts, line2, waitingOn());

        Zone st;
        st.id = kZoneStock;
        st.lay = Lay::Pile;
        st.x = 880;
        st.y = 60;
        st.scale = 0.7f;
        st.label = "Pack";
        st.showEmpty = true;
        if (!stock_.empty()) st.cards.push_back(SceneCard{kNoCard, false});
        st.count = static_cast<int>(stock_.size());
        sc.zones.push_back(st);

        const bool myTurn = seated && phase_ == kPlaying && viewer == turn_;
        std::vector<Card> shown;
        if (seated) shown = sortedHand(hand(viewer));
        const auto chosen = myTurn ? selectedCards(sel, kZoneHand, shown) : std::vector<Card>{};
        const auto chosenItems = myTurn ? selectedItems(sel) : std::vector<int>{};
        layoutTable(sc, sel, myTurn);

        if (seated) {
            // At most four cards: side by side, not overlapping, centred.
            Zone h = handZone(shown, nullptr, myTurn ? sel : std::vector<Pick>{});
            h.lay = Lay::Row;
            const float k = static_cast<float>(shown.size());
            h.x = (kScreenW - (k * kCardW + (k - 1) * 6)) / 2;
            sc.zones.push_back(h);
        }

        if (phase_ == kOver) {
            sc.prompt = resultText();
        } else if (myTurn) {
            const Card c = chosen.empty() ? kNoCard : chosen[0];
            if (c == kNoCard) sc.prompt = "Your turn: click a card in your hand.";
            else if (chosenItems.empty()) sc.prompt = "Play the " + cardName(c) + ": click table cards, then Take or Build - or Trail.";
            else sc.prompt = "Play the " + cardName(c) + " on the cards picked: Take or Build?";
            Action take;
            sc.buttons.push_back({kBtnTake, "Take", c != kNoCard && takeAction(viewer, c, chosenItems, take)});
            if (c != kNoCard && !chosenItems.empty())
                for (int v : buildValues(viewer, c, chosenItems)) sc.buttons.push_back({kBtnBuild + v, "Build " + std::to_string(v)});
            sc.buttons.push_back({kBtnTrail, "Trail", c != kNoCard && trailOk(viewer)});
        } else {
            sc.prompt = "Waiting for " + seatName(turn_) + ".";
        }

        sc.sidebar.push_back((royal() ? std::string("Royal Casino") : std::string("Casino")) + ", deal " +
                             std::to_string(dealNo_) + (target() > 0 ? ", to " + std::to_string(target()) : ""));
        sc.sidebar.push_back("Hand " + std::to_string(round_) + " of " + std::to_string(rounds()) +
                             (stock_.empty() ? " (last)" : ""));
        for (int sd = 0; sd < sides(); ++sd) {
            int spades = 0;
            for (Card c : taken_[static_cast<size_t>(sd)]) spades += suitOf(c) == kSpades;
            std::string l = sideName(sd) + ": " + countOf(score_[static_cast<size_t>(sd)], "point") + ", " +
                            countOf(static_cast<long long>(taken_[static_cast<size_t>(sd)].size()), "card") + ", " +
                            countOf(spades, "spade");
            if (sweepsScored() && sweeps_[static_cast<size_t>(sd)]) l += ", " + countOf(sweeps_[static_cast<size_t>(sd)], "sweep");
            sc.sidebar.push_back(l);
        }
        if (lastCapturer_ >= 0) sc.sidebar.push_back("Last capture: " + seatName(lastCapturer_));
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer < 0 || viewer >= seats() || phase_ != kPlaying || viewer != turn_) return r;
        const auto shown = sortedHand(hand(viewer));
        auto act = [&](const Action& a) {
            if (isLegal(a)) {
                r.act = true;
                r.action = a;
                sel.clear();
            }
        };
        if (p.kind == Pick::CardPick && p.zone == kZoneHand && p.index >= 0 && p.index < static_cast<int>(shown.size())) {
            const bool was = isSelected(sel, kZoneHand, p.index);
            std::vector<Pick> keep;
            for (const Pick& q : sel)
                if (q.zone != kZoneHand) keep.push_back(q);
            if (!was) keep.push_back(p);
            sel = keep;
            return r;
        }
        if (p.kind == Pick::CardPick && p.zone >= kZoneItem && p.zone < kZoneItem + static_cast<int>(table_.size())) {
            toggle(sel, {Pick::CardPick, p.zone, 0, -1}, 64);
            return r;
        }
        if (p.kind != Pick::ButtonPick) return r;
        const auto chosen = selectedCards(sel, kZoneHand, shown);
        if (chosen.empty()) return r;
        const Card c = chosen[0];
        const auto items = selectedItems(sel);
        if (p.button == kBtnTrail) {
            act({kTrail, viewer, {c}}); // any table cards picked are ignored
        } else if (p.button == kBtnTake) {
            Action a;
            if (takeAction(viewer, c, items, a)) act(a);
        } else if (p.button > kBtnBuild && p.button <= kBtnBuild + 14) {
            Action a{kBuild, viewer, {c, p.button - kBtnBuild}};
            for (int i : items) a.args.push_back(table_[static_cast<size_t>(i)].cards[0]);
            act(a);
        }
        return r;
    }

protected:
    void doApply(const Action& a) override { play(a, true); }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // The pack and the other hands could hold any of the unseen cards.
        std::vector<Card*> slots;
        for (int s = 0; s < seats(); ++s)
            if (s != seat)
                for (Card& c : hands_[static_cast<size_t>(s)]) slots.push_back(&c);
        for (Card& c : stock_) slots.push_back(&c);
        shuffleSlots(slots, rng);
        // But everyone knows a builder holds a card to take their build:
        // swap one in from elsewhere if the shuffle took it away.
        for (const Item& it : table_) {
            if (!it.build() || it.owner == seat) continue;
            auto& h = hands_[static_cast<size_t>(it.owner)];
            bool ok = false;
            for (Card c : h) ok = ok || takesValue(c, it.value);
            if (ok || h.empty()) continue;
            for (Card* p : slots) {
                if (!takesValue(*p, it.value) || std::find_if(h.begin(), h.end(), [&](const Card& x) { return &x == p; }) != h.end())
                    continue;
                std::swap(*p, h[0]);
                break;
            }
        }
    }

private:
    std::vector<std::vector<Card>> hands_;
    std::vector<Item> table_;
    std::vector<Card> stock_;           // next card to deal is last
    std::vector<std::vector<Card>> taken_; // per side
    std::vector<int> score_, sweeps_;   // per side
    Phase phase_ = kPlaying;
    int turn_ = 0, dealer_ = 0, lastCapturer_ = -1;
    int dealNo_ = 0, round_ = 0;
    Card lastCard_ = kNoCard;           // the card just played to the table (shown highlighted)

    bool royal() const { return setup_.opt(kOptVariant) == 1; }
    bool sweepsScored() const { return setup_.opt(kOptSweeps) == 1; }
    int target() const {
        static const int t[] = {21, 11, 0};
        const int o = setup_.opt(kOptTarget);
        return o >= 0 && o < 3 ? t[o] : 21;
    }
    bool partners() const { return seats() == 4 && setup_.opt(kOptPartners) == 0; }
    int sides() const { return partners() ? 2 : seats(); }
    size_t side(int s) const { return static_cast<size_t>(partners() ? s % 2 : s); }
    std::string sideName(int sd) const {
        if (!partners()) return seatName(sd);
        return seatName(sd) + "+" + seatName(sd + 2);
    }
    int rounds() const { return 48 / (4 * seats()); }
    int maxBuild() const { return royal() ? 14 : 10; }
    const std::vector<Card>& hand(int s) const { return hands_[static_cast<size_t>(s)]; }

    // A card's value when it is part of a sum (0: can't be, a court card in Casino).
    int value(Card c) const {
        const int r = rankOf(c);
        if (r == kAce) return 1;
        if (r > 10) return royal() ? r : 0;
        return r;
    }
    // Can card c take a build or set worth v?
    bool takesValue(Card c, int v) const {
        if (value(c) == v && v > 0) return true;
        return royal() && rankOf(c) == kAce && v == 14;
    }
    Item loose(Card c) const {
        Item it;
        it.cards = {c};
        it.value = value(c);
        return it;
    }

    void reset() {
        const auto n = static_cast<size_t>(seats());
        hands_.assign(n, {});
        taken_.assign(n, {});
        score_.assign(n, 0);
        sweeps_.assign(n, 0);
    }

    // The table items named by their first cards in args[from..].
    bool itemsOf(const std::vector<int>& args, size_t from, std::vector<int>& idx) const {
        idx.clear();
        for (size_t k = from; k < args.size(); ++k) {
            int found = -1;
            for (size_t i = 0; i < table_.size(); ++i)
                if (table_[i].cards[0] == args[k]) found = static_cast<int>(i);
            if (found < 0 || std::find(idx.begin(), idx.end(), found) != idx.end()) return false;
            idx.push_back(found);
        }
        return true;
    }

    bool trailOk(int seat) const {
        for (const Item& it : table_)
            if (it.owner == seat) return false;
        return true;
    }

    bool captureOk(Card c, const std::vector<int>& idx) const {
        if (idx.empty()) return false;
        if (!royal() && rankOf(c) > 10 && rankOf(c) != kAce) {
            // A court card takes one court card of its rank.
            if (idx.size() != 1) return false;
            const Item& it = table_[static_cast<size_t>(idx[0])];
            return !it.build() && rankOf(it.cards[0]) == rankOf(c);
        }
        std::vector<int> vals;
        for (int v : {1, 14}) {
            if (v == 14 && !(royal() && rankOf(c) == kAce)) continue;
            const int cv = v == 14 ? 14 : value(c);
            if (cv <= 0) continue;
            bool ok = true;
            vals.clear();
            for (int i : idx) {
                const Item& it = table_[static_cast<size_t>(i)];
                if (it.build()) ok = ok && it.value == cv;
                else vals.push_back(it.value);
            }
            if (ok && splits(vals, cv)) return true;
        }
        return false;
    }

    bool buildOk(int seat, Card c, int V, const std::vector<int>& idx) const {
        const int cv = value(c);
        if (idx.empty() || cv <= 0 || V < 2 || V > maxBuild() || cv > V) return false;
        // The builder must keep a card to take it.
        bool holds = false, skipped = false;
        for (Card h : hand(seat)) {
            if (h == c && !skipped) {
                skipped = true;
                continue;
            }
            holds = holds || takesValue(h, V);
        }
        if (!holds) return false;
        // A build of V already on the table must be added to, not doubled.
        for (size_t i = 0; i < table_.size(); ++i)
            if (table_[i].build() && table_[i].value == V && std::find(idx.begin(), idx.end(), static_cast<int>(i)) == idx.end())
                return false;
        std::vector<int> looseVals;
        std::vector<int> singles;
        for (int i : idx) {
            const Item& it = table_[static_cast<size_t>(i)];
            if (!it.build()) {
                if (it.value <= 0) return false;
                looseVals.push_back(it.value);
            } else if (isMultiple(it)) {
                if (it.value != V) return false; // a multiple build can't change its number
            } else {
                singles.push_back(it.value);
            }
        }
        // Either the card makes a set with loose cards (every single build
        // already worth V), or it raises exactly one single build to V.
        bool allV = true;
        for (int sv : singles) allV = allV && sv == V;
        if (allV) {
            std::vector<int> withCard = looseVals;
            withCard.push_back(cv);
            if (splits(withCard, V)) return true;
        }
        for (size_t k = 0; k < singles.size(); ++k) {
            if (singles[k] + cv != V) continue;
            bool rest = true;
            for (size_t j = 0; j < singles.size(); ++j)
                if (j != k) rest = rest && singles[j] == V;
            if (rest && splits(looseVals, V)) return true;
        }
        return false;
    }

    bool isMultiple(const Item& it) const {
        int sum = 0;
        for (Card c : it.cards) sum += value(c);
        return sum > it.value;
    }

    // After playing c (taking or merging the items idx, or making a build of
    // newBuild), every build the seat owns must still have a card to take it.
    bool keepsPromises(int seat, Card c, const std::vector<int>& idx, int newBuild) const {
        std::vector<Card> h = hand(seat);
        removeCards(h, {c});
        auto holds = [&](int v) {
            for (Card x : h)
                if (takesValue(x, v)) return true;
            return false;
        };
        for (size_t i = 0; i < table_.size(); ++i) {
            const Item& it = table_[i];
            if (it.owner != seat || std::find(idx.begin(), idx.end(), static_cast<int>(i)) != idx.end()) continue;
            if (!holds(it.value)) return false;
        }
        return newBuild == 0 || holds(newBuild);
    }

    // Items that could be part of a capture by c.
    std::vector<int> captureCandidates(Card c) const {
        std::vector<int> v;
        for (size_t i = 0; i < table_.size(); ++i) {
            const Item& it = table_[i];
            if (!royal() && rankOf(c) > 10 && rankOf(c) != kAce) {
                if (!it.build() && rankOf(it.cards[0]) == rankOf(c)) v.push_back(static_cast<int>(i));
                continue;
            }
            const int top = royal() && rankOf(c) == kAce ? 14 : value(c);
            if (it.build() ? (takesValue(c, it.value)) : (it.value > 0 && it.value <= top)) v.push_back(static_cast<int>(i));
        }
        return v;
    }

    std::vector<Action> captures(int seat, Card c) const {
        std::vector<Action> out;
        const auto cand = captureCandidates(c);
        const int k = std::min<int>(static_cast<int>(cand.size()), 14);
        for (int mask = 1; mask < (1 << k); ++mask) {
            std::vector<int> idx;
            for (int b = 0; b < k; ++b)
                if (mask >> b & 1) idx.push_back(cand[static_cast<size_t>(b)]);
            if (!captureOk(c, idx) || !keepsPromises(seat, c, idx, 0)) continue;
            Action a{kCapture, seat, {c}};
            for (int i : idx) a.args.push_back(table_[static_cast<size_t>(i)].cards[0]);
            out.push_back(a);
        }
        return out;
    }

    std::vector<Action> builds(int seat, Card c) const {
        std::vector<Action> out;
        const int cv = value(c);
        if (cv <= 0) return out;
        for (int V = std::max(2, cv); V <= maxBuild(); ++V) {
            bool holds = false, skipped = false;
            for (Card h : hand(seat)) {
                if (h == c && !skipped) {
                    skipped = true;
                    continue;
                }
                holds = holds || takesValue(h, V);
            }
            if (!holds) continue;
            std::vector<int> cand;
            for (size_t i = 0; i < table_.size(); ++i) {
                const Item& it = table_[i];
                if (!it.build() ? (it.value > 0 && it.value <= V) : (it.value == V || (!isMultiple(it) && it.value + cv == V)))
                    cand.push_back(static_cast<int>(i));
            }
            const int k = std::min<int>(static_cast<int>(cand.size()), 12);
            for (int mask = 1; mask < (1 << k); ++mask) {
                std::vector<int> idx;
                int sum = cv;
                for (int b = 0; b < k; ++b)
                    if (mask >> b & 1) {
                        idx.push_back(cand[static_cast<size_t>(b)]);
                        const Item& it = table_[static_cast<size_t>(cand[static_cast<size_t>(b)])];
                        sum += it.build() ? (isMultiple(it) ? V : it.value) : it.value;
                    }
                if (sum % V) continue;
                if (!buildOk(seat, c, V, idx) || !keepsPromises(seat, c, idx, V)) continue;
                Action a{kBuild, seat, {c, V}};
                for (int i : idx) a.args.push_back(table_[static_cast<size_t>(i)].cards[0]);
                out.push_back(a);
            }
        }
        return out;
    }

    // The Take button: the items picked, or with none picked the biggest
    // capture this card can make.
    bool takeAction(int seat, Card c, const std::vector<int>& items, Action& out) const {
        if (!items.empty()) {
            out = Action{kCapture, seat, {c}};
            for (int i : items) out.args.push_back(table_[static_cast<size_t>(i)].cards[0]);
            return isLegal(out);
        }
        const auto cs = captures(seat, c);
        if (cs.empty()) return false;
        size_t best = 0;
        int most = -1;
        for (size_t i = 0; i < cs.size(); ++i) {
            int k = 0;
            for (size_t j = 1; j < cs[i].args.size(); ++j)
                for (const Item& it : table_)
                    if (it.cards[0] == cs[i].args[j]) k += static_cast<int>(it.cards.size());
            if (k > most) most = k, best = i;
        }
        out = cs[best];
        return true;
    }

    std::vector<int> buildValues(int seat, Card c, const std::vector<int>& items) const {
        std::vector<int> v;
        for (int V = 2; V <= maxBuild(); ++V)
            if (buildOk(seat, c, V, items) && keepsPromises(seat, c, items, V)) v.push_back(V);
        return v;
    }

    std::vector<int> selectedItems(const std::vector<Pick>& sel) const {
        std::vector<int> v;
        for (const Pick& p : sel)
            if (p.kind == Pick::CardPick && p.zone >= kZoneItem && p.zone < kZoneItem + static_cast<int>(table_.size()))
                v.push_back(p.zone - kZoneItem);
        std::sort(v.begin(), v.end());
        return v;
    }

    // The table: each loose card or build is a zone, laid out in rows.
    void layoutTable(Scene& sc, const std::vector<Pick>& sel, bool myTurn) const {
        const float left = 270, right = 1010;
        struct Fit {
            float scale, top, step;
            int rows;
        };
        static const Fit fits[] = {{0.8f, 185, 112, 3}, {0.6f, 175, 84, 4}, {0.5f, 175, 80, 4}};
        Fit use = fits[2];
        for (const Fit& f : fits) {
            float x = left;
            int row = 0;
            for (const Item& it : table_) {
                const float w = static_cast<float>(it.cards.size()) * (kCardW * f.scale + 6 * f.scale) + 14;
                if (x + w > right && x > left) ++row, x = left;
                x += w;
            }
            if (row < f.rows) {
                use = f;
                break;
            }
        }
        // First which row each item goes in, then each row centred across the
        // table, and the rows together centred between the top seat and the
        // buttons.
        const int zones = std::min<int>(static_cast<int>(table_.size()), kMaxItemZones);
        std::vector<int> rowOf(static_cast<size_t>(zones));
        std::vector<float> rowW(static_cast<size_t>(use.rows), 0);
        {
            float x = left;
            int row = 0;
            for (int i = 0; i < zones; ++i) {
                const Item& it = table_[static_cast<size_t>(i)];
                const float w = static_cast<float>(it.cards.size()) * (kCardW * use.scale + 6 * use.scale) + 14;
                if (x + w > right && x > left && row + 1 < use.rows) ++row, x = left;
                rowOf[static_cast<size_t>(i)] = row;
                x += w;
                rowW[static_cast<size_t>(row)] = x - left - 14; // no gap after the last item
            }
        }
        int used = 0;
        for (int r : rowOf) used = std::max(used, r + 1);
        const float blockH = static_cast<float>(std::max(used, 1) - 1) * use.step + kCardH * use.scale;
        const float areaTop = use.top, areaBottom = 480; // above the buttons and the person's plate
        const float top = std::max(areaTop, areaTop + (areaBottom - areaTop - blockH) / 2);
        std::vector<float> rowX(static_cast<size_t>(use.rows));
        for (size_t r = 0; r < rowX.size(); ++r) rowX[r] = std::max(left, kScreenW / 2 - rowW[r] / 2);
        for (int i = 0; i < zones; ++i) {
            const Item& it = table_[static_cast<size_t>(i)];
            const float w = static_cast<float>(it.cards.size()) * (kCardW * use.scale + 6 * use.scale) + 14;
            const int row = rowOf[static_cast<size_t>(i)];
            Zone z;
            z.id = kZoneItem + i;
            z.lay = Lay::Row;
            z.scale = use.scale;
            z.x = rowX[static_cast<size_t>(row)];
            z.y = top + use.step * static_cast<float>(row);
            const bool picked = myTurn && isSelected(sel, z.id, 0);
            for (Card c : it.cards) {
                SceneCard s{c, true};
                s.sel = picked;
                s.glow = c == lastCard_;
                z.cards.push_back(s);
            }
            if (it.build()) z.label = "Build " + std::to_string(it.value) + ", " + seatName(it.owner);
            sc.zones.push_back(z);
            rowX[static_cast<size_t>(row)] += w;
        }
    }

    // ---- Playing ------------------------------------------------------------

    void startDeal() {
        ++dealNo_;
        round_ = 0;
        std::vector<Card> deck = makeDeck();
        rng_.shuffle(deck);
        stock_ = deck;
        table_.clear();
        lastCapturer_ = -1;
        lastCard_ = kNoCard;
        for (auto& t : taken_) t.clear();
        std::fill(sweeps_.begin(), sweeps_.end(), 0);
        say(seatName(dealer_) + " deals.");
        // In twos: two to each player, two to the table, and again.
        for (int twice = 0; twice < 2; ++twice) {
            for (int i = 1; i <= seats(); ++i)
                for (int k = 0; k < 2; ++k) {
                    hands_[static_cast<size_t>((dealer_ + i) % seats())].push_back(stock_.back());
                    stock_.pop_back();
                }
            for (int k = 0; k < 2; ++k) {
                table_.push_back(loose(stock_.back()));
                stock_.pop_back();
            }
        }
        round_ = 1;
        std::vector<Card> t;
        for (const Item& it : table_) t.push_back(it.cards[0]);
        say("On the table: " + listCards(t) + ".");
        turn_ = (dealer_ + 1) % seats();
    }

    void dealRound() {
        for (int i = 1; i <= seats(); ++i)
            for (int k = 0; k < 4; ++k) {
                hands_[static_cast<size_t>((dealer_ + i) % seats())].push_back(stock_.back());
                stock_.pop_back();
            }
        ++round_;
        say(std::string("Four more cards each") + (stock_.empty() ? ": the last of the pack." : "."));
        turn_ = (dealer_ + 1) % seats();
    }

    // Plays an action without the end-of-deal bookkeeping's randomness
    // mattering (used by the Expert's look-ahead on a copy).
    void doApplyQuiet(const Action& a) { play(a, false); }

    void play(const Action& a, bool full) {
        const int s = a.seat;
        const Card c = a.args[0];
        removeCards(hands_[static_cast<size_t>(s)], {c});
        if (a.type == kTrail) {
            table_.push_back(loose(c));
            lastCard_ = c;
            say(seatName(s) + " trails the " + cardName(c) + ".");
        } else {
            std::vector<int> idx;
            itemsOf(a.args, a.type == kBuild ? 2 : 1, idx);
            std::vector<Card> cards;
            for (int i : idx) {
                const auto& v = table_[static_cast<size_t>(i)].cards;
                cards.insert(cards.end(), v.begin(), v.end());
            }
            const int first = *std::min_element(idx.begin(), idx.end());
            std::sort(idx.rbegin(), idx.rend());
            if (a.type == kCapture) {
                for (int i : idx) table_.erase(table_.begin() + i);
                auto& got = taken_[side(s)];
                got.push_back(c);
                got.insert(got.end(), cards.begin(), cards.end());
                lastCapturer_ = s;
                lastCard_ = kNoCard;
                say(seatName(s) + " takes the " + listCards(cards) + " with the " + cardName(c) + ".");
                if (table_.empty()) {
                    say(seatName(s) + " sweeps the table!");
                    ++sweeps_[side(s)];
                }
            } else {
                const int V = a.args[1];
                const bool raised = std::any_of(idx.begin(), idx.end(), [&](int i) { return table_[static_cast<size_t>(i)].build(); });
                for (int i : idx) table_.erase(table_.begin() + i);
                Item b;
                b.cards = cards;
                b.cards.push_back(c);
                b.value = V;
                b.owner = s;
                table_.insert(table_.begin() + std::min<int>(first, static_cast<int>(table_.size())), b);
                lastCard_ = c;
                say(seatName(s) + (raised ? " adds the " : " builds the ") + cardName(c) + (raised ? " to make " : " on the ") +
                    (raised ? "a build of " + std::to_string(V) : listCards(cards) + ": a build of " + std::to_string(V)) + ".");
            }
        }
        // Next player, a new round of cards, or the end of the deal.
        turn_ = (s + 1) % seats();
        bool empty = true;
        for (const auto& h : hands_) empty = empty && h.empty();
        if (!empty) return;
        if (!stock_.empty()) {
            if (full) dealRound();
            else phase_ = kOver; // the look-ahead stops here
            return;
        }
        if (!full) {
            phase_ = kOver;
            return;
        }
        endDeal();
    }

    void endDeal() {
        std::vector<Card> rest;
        for (const Item& it : table_) rest.insert(rest.end(), it.cards.begin(), it.cards.end());
        table_.clear();
        if (!rest.empty() && lastCapturer_ >= 0) {
            say(seatName(lastCapturer_) + " captured last and takes what is left: " + listCards(rest) + ".");
            auto& got = taken_[side(lastCapturer_)];
            got.insert(got.end(), rest.begin(), rest.end());
        }
        // Score the deal.
        const int ns = sides();
        std::vector<int> pts(static_cast<size_t>(ns), 0), cards(static_cast<size_t>(ns)), spades(static_cast<size_t>(ns), 0);
        std::ostringstream sum;
        sum << "End of deal " << dealNo_ << "\n\n";
        for (int sd = 0; sd < ns; ++sd) {
            cards[static_cast<size_t>(sd)] = static_cast<int>(taken_[static_cast<size_t>(sd)].size());
            for (Card c : taken_[static_cast<size_t>(sd)]) spades[static_cast<size_t>(sd)] += suitOf(c) == kSpades;
        }
        auto mostOf = [&](const std::vector<int>& v) {
            int best = -1, who = -1;
            bool tie = false;
            for (int sd = 0; sd < ns; ++sd) {
                if (v[static_cast<size_t>(sd)] > best) best = v[static_cast<size_t>(sd)], who = sd, tie = false;
                else if (v[static_cast<size_t>(sd)] == best) tie = true;
            }
            return tie ? -1 : who;
        };
        for (int sd = 0; sd < ns; ++sd) {
            std::vector<std::string> why;
            int p = 0;
            if (mostOf(cards) == sd) p += 3, why.push_back("most cards 3");
            if (mostOf(spades) == sd) p += 1, why.push_back("most spades 1");
            for (Card c : taken_[static_cast<size_t>(sd)]) {
                if (c == makeCard(kDiamonds, 10)) p += 2, why.push_back("Big Casino 2");
                if (c == makeCard(kSpades, 2)) p += 1, why.push_back("Little Casino 1");
                if (rankOf(c) == kAce) p += 1, why.push_back(std::string("Ace of ") + suitName(suitOf(c)) + " 1");
            }
            if (sweepsScored() && sweeps_[static_cast<size_t>(sd)]) {
                p += sweeps_[static_cast<size_t>(sd)];
                why.push_back("sweeps " + std::to_string(sweeps_[static_cast<size_t>(sd)]));
            }
            pts[static_cast<size_t>(sd)] = p;
            score_[static_cast<size_t>(sd)] += p;
            std::string w;
            for (size_t i = 0; i < why.size(); ++i) w += (i ? ", " : "") + why[i];
            sum << sideName(sd) << ": " << countOf(cards[static_cast<size_t>(sd)], "card") << ", "
                << countOf(spades[static_cast<size_t>(sd)], "spade") << ": " << countOf(p, "point")
                << (w.empty() ? "" : " (" + w + ")") << "\n";
            say(sideName(sd) + " scores " + std::to_string(p) + (w.empty() ? "." : ": " + w + "."));
        }
        sum << "\nScores:";
        for (int sd = 0; sd < ns; ++sd) sum << "  " << sideName(sd) << " " << score_[static_cast<size_t>(sd)];
        sum << "\n";
        // The end: someone at the target with the most (a tie plays on), or after one deal.
        int top = -1, count = 0;
        for (int sd = 0; sd < ns; ++sd) top = std::max(top, score_[static_cast<size_t>(sd)]);
        for (int sd = 0; sd < ns; ++sd) count += score_[static_cast<size_t>(sd)] == top;
        const bool over = target() == 0 || (top >= target() && count == 1);
        for (auto& h : hands_) h.clear();
        if (over) {
            phase_ = kOver;
            sum << "\n" << resultText();
            say(resultText());
            pause(sum.str());
            return;
        }
        if (top >= target()) sum << "\nA tie at the top: another deal.";
        pause(sum.str());
        dealer_ = (dealer_ + 1) % seats();
        startDeal();
    }

    // The most the seat can gain by one capture now (for the Expert's look-ahead).
    long long bestTake(int seat) const {
        long long best = 0;
        for (Card c : hand(seat))
            for (const Action& a : captures(seat, c)) {
                long long g = worth(c);
                size_t took = 0;
                for (size_t k = 1; k < a.args.size(); ++k)
                    for (const Item& it : table_)
                        if (it.cards[0] == a.args[k]) {
                            for (Card x : it.cards) g += worth(x);
                            took += 1;
                        }
                if (took == table_.size() && sweepsScored()) g += 1000;
                best = std::max(best, g);
            }
        return best;
    }

    // Normal's judgement of a move, in thousandths of a point.
    long long evaluate(const Action& a) const {
        const int s = a.seat;
        const Card c = a.args[0];
        if (a.type == kTrail) {
            long long sc = -worth(c);
            // Courts are hard to use in Casino; trail them sooner.
            if (!royal() && rankOf(c) > 10 && rankOf(c) != kAce) sc += 60;
            // Trailing onto a table that adds up nicely invites a sweep.
            return sc - static_cast<long long>(table_.empty() ? 300 : 0);
        }
        std::vector<int> idx;
        itemsOf(a.args, a.type == kBuild ? 2 : 1, idx);
        long long g = worth(c);
        for (int i : idx)
            for (Card x : table_[static_cast<size_t>(i)].cards) g += worth(x);
        if (a.type == kCapture) {
            long long sc = g + 50 * static_cast<long long>(idx.size());
            if (idx.size() == table_.size()) sc += sweepsScored() ? 1000 : 150;
            // Taking a build someone else made spoils their plan.
            for (int i : idx)
                if (table_[static_cast<size_t>(i)].build() && table_[static_cast<size_t>(i)].owner != s) sc += 100;
            return sc;
        }
        // A build is likely (not certain) to be taken next turn; keep a spare
        // capturing card if possible.
        int spare = 0;
        for (Card h : hand(s))
            if (h != c && takesValue(h, a.args[1])) ++spare;
        return g * 6 / 10 + (spare > 1 ? 80 : 0) - 40;
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Casino>(s); }

} // namespace

namespace family {
std::unique_ptr<Match> casinoAt(const Setup& s, const Position& p) { return std::make_unique<Casino>(s, p); }
} // namespace family

const GameInfo& casinoInfo() {
    static const GameInfo info{
        "casino",
        "Casino",
        "Family games",
        "Capture cards from the table by pairing and building.",
        2,
        4,
        2,
        false,
        {
            {"variant", "Game", "Royal Casino gives the court cards values (Jack 11, Queen 12, King 13) and Aces 1 or 14.",
             {"Casino", "Royal Casino"}, 0},
            {"sweeps", "Sweeps", "Whether clearing the table with a capture scores a point.", {"Not scored", "1 point each"}, 0},
            {"target", "Game length", "Points to win, or a single deal.", {"21 points", "11 points", "One deal"}, 0},
            {"partners", "Four players", "With four players: partners sitting opposite, or each for themselves.",
             {"Partners", "Each for themselves"}, 0},
        },
        &create,
        3,
    };
    return info;
}

} // namespace ct
