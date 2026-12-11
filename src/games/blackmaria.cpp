// Black Maria (docs/rules/blackmaria.md): the British cousin of Hearts. Every
// heart costs a point, and the Queen, King and Ace of Spades cost 13, 10
// and 7. Three cards are always passed to the right; hearts may be led at
// any time. Options for the other scoring schemes, passing and length.
#include <algorithm>
#include <sstream>

#include "cards/table.hpp"
#include "families/classictricks/rig.hpp"
#include "families/tricks/trickmatch.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using tricks::Play;

enum Opt { kOptScoring, kOptPassing, kOptLength };
enum ActType { kPass = 0, kPlay = 1 };
enum Phase { kPassing, kPlaying, kOver };
enum ButtonId { kBtnPass = 1 };

constexpr Card kQS = makeCard(kSpades, kQueen);
constexpr Card kKS = makeCard(kSpades, kKing);
constexpr Card kAS = makeCard(kSpades, kAce);

const tricks::TrickRules kNoTrump{};

class BlackMaria : public tricks::TrickMatch {
public:
    explicit BlackMaria(const Setup& s) : TrickMatch(s) {
        init();
        dealer_ = rng_.below(seats());
        startHand();
    }

    // Tests: a deal set by hand.
    BlackMaria(const Setup& s, const classic::Rig& r) : TrickMatch(s) {
        init();
        dealer_ = (r.dealer + seats() - 1) % seats(); // startHand moves the deal on
        if (r.scores.size() == static_cast<size_t>(seats())) scores_ = r.scores;
        startHand();
        hands_ = r.hands;
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<BlackMaria>(*this); }
    const std::vector<int>& scoreList() const { return scores_; }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        std::vector<int> w;
        if (phase_ == kPassing) {
            for (int s = 0; s < seats(); ++s)
                if (passes_[static_cast<size_t>(s)].empty()) w.push_back(s);
        } else if (phase_ == kPlaying) {
            w.push_back(turn_);
        }
        return w;
    }

    bool isLegal(const Action& a) const override {
        if (a.seat < 0 || a.seat >= seats()) return false;
        const auto& hand = hands_[static_cast<size_t>(a.seat)];
        if (a.type == kPass) {
            if (phase_ != kPassing || !passes_[static_cast<size_t>(a.seat)].empty() || a.args.size() != 3) return false;
            const std::vector<Card> c(a.args.begin(), a.args.end());
            if (c[0] == c[1] || c[0] == c[2] || c[1] == c[2]) return false;
            return hasAll(hand, c);
        }
        if (a.type == kPlay)
            return phase_ == kPlaying && a.seat == turn_ && a.args.size() == 1 && hasCard(legalPlays(a.seat), a.args[0]);
        return false;
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (seat < 0 || seat >= seats()) return v;
        if (phase_ == kPassing && passes_[static_cast<size_t>(seat)].empty()) {
            const auto& h = hands_[static_cast<size_t>(seat)];
            for (size_t i = 0; i < h.size(); ++i)
                for (size_t j = i + 1; j < h.size(); ++j)
                    for (size_t k = j + 1; k < h.size(); ++k) v.push_back({kPass, seat, {h[i], h[j], h[k]}});
        } else if (phase_ == kPlaying && seat == turn_) {
            for (Card c : legalPlays(seat)) v.push_back({kPlay, seat, {c}});
        }
        return v;
    }

    std::vector<int> standings() const override {
        std::vector<int> order(static_cast<size_t>(seats()));
        for (int s = 0; s < seats(); ++s) order[static_cast<size_t>(s)] = s;
        std::stable_sort(order.begin(), order.end(),
                         [&](int a, int b) { return scores_[static_cast<size_t>(a)] < scores_[static_cast<size_t>(b)]; });
        return order;
    }

    std::string resultText() const override {
        const auto st = standings();
        // Why the game ended: the highest score reached the limit (the
        // result box lists the scores).
        const int top = st.back();
        if (scores_[static_cast<size_t>(top)] >= limit())
            return seatName(st[0]) + " wins: " + seatName(top) + " reached " + std::to_string(limit()) + ".";
        return seatName(st[0]) + " wins with " + countOf(scores_[static_cast<size_t>(st[0])], "point") + "!";
    }

    std::string resultScore(int s) const override { return countOf(scores_[static_cast<size_t>(s)], "point"); }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int n = seats(), v = std::max(0, viewer);
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Black Maria, the British cousin of Hearts. The aim is to take as FEW points as you "
                     "can. " + penaltyText() + " When someone reaches " + std::to_string(limit()) +
                         " points, the player with the lowest score wins.",
                     kPointNothing});
        t.push_back({"These are your cards, sorted by suit. Only you can see them.", kZoneHand});
        t.push_back({"The other players sit around the table. You see only the backs of their cards.",
                     kZoneOpponent + (v + 1) % n});
        if (passOffset_ != 0)
            t.push_back({"Before playing, everyone passes three cards " + passName() +
                             ". Get rid of danger: the Queen, King and Ace of Spades if you have few spades to "
                             "protect them, and high hearts. Click three cards, then press Pass cards.",
                         kZoneHand});
        t.push_back({"A trick: the player on the dealer's left leads any card, then each player in turn plays one. "
                     "You must play the suit led if you can. The highest card of that suit wins the trick, and its "
                     "winner leads next. There are no trumps, and hearts may be led at any time.",
                     kPointNothing});
        t.push_back({"The name plates show each player's score and the points they have taken this hand.", kPointTags});
        t.push_back({"The scores and the penalty cards are listed here.", kPointSidebar});
        t.push_back({"Every move is written here, newest at the bottom.", kPointLog});
        t.push_back({"This line always says what to do now. Rules shows the full rules at any time.", kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        if (phase_ == kPassing) {
            if (!passes_[static_cast<size_t>(seat)].empty()) return "Waiting for the others to choose their cards.";
            const int to = (seat + passOffset_) % seats();
            return "Choose three cards to pass " + passName() + " to " + seatName(to) +
                   ". Good cards to pass: the Queen of Spades, and the King and Ace of Spades unless you hold "
                   "several low spades to guard them; high hearts; and the high cards of a suit you hold few of, "
                   "so you can run out of it and throw penalty cards later. Click a card to pick it, click again "
                   "to put it back, then press Pass cards.";
        }
        if (seat != turn_) return "Waiting for " + seatName(turn_) + ".";
        int pts = 0;
        for (const Play& p : trick_) pts += cardPoints(p.second);
        std::string t = "You have taken " + std::to_string(handPoints(seat)) + " points this hand. ";
        if (!trick_.empty()) t += pts > 0 ? "This trick holds " + std::to_string(pts) + " points. " : "This trick holds no points yet. ";
        if (!trick_.empty() && !tricks::hasSuit(hands_[static_cast<size_t>(seat)], suitOf(trick_[0].second), kNoTrump))
            t += "You can't follow suit: this is your chance to throw away a penalty card (the Queen of Spades "
                 "first, then the King or Ace of Spades, then high hearts) for someone else to take. ";
        return t + playHelp(seat, legalPlays(seat), kNoTrump, -1, -1);
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        if (phase_ == kPassing) return {kPass, seat, choosePass(seat, level)};
        if (phase_ != kPlaying) return {};
        const auto legal = legalPlays(seat);
        if (level >= 3 && legal.size() > 1) {
            std::vector<Action> cands;
            for (Card c : legal) cands.push_back({kPlay, seat, {c}});
            return searchBest(seat, cands, std::max(6, 72 / static_cast<int>(legal.size())), rng);
        }
        return {kPlay, seat, {heuristicPlay(seat, level, rng)}};
    }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc;
        const int n = seats();
        const bool seated = viewer >= 0 && viewer < n;
        std::vector<int> counts(static_cast<size_t>(n));
        std::vector<std::string> line2(static_cast<size_t>(n));
        for (int s = 0; s < n; ++s) {
            counts[static_cast<size_t>(s)] = static_cast<int>(hands_[static_cast<size_t>(s)].size());
            std::string l = "Score " + std::to_string(scores_[static_cast<size_t>(s)]);
            const int pts = handPoints(s);
            if (phase_ == kPlaying && pts != 0) l += "  (hand " + std::to_string(pts) + ")";
            if (phase_ == kPassing && !passes_[static_cast<size_t>(s)].empty()) l += "  - passed";
            if (s == dealer_) l += "  (dealer)";
            line2[static_cast<size_t>(s)] = l;
        }
        addTable(sc, viewer, n, counts, line2, waitingOn());
        spreadTopRow(sc);
        auto centre = n >= 6 ? &tricks::addCentreRow : &addCentre;
        if (!trick_.empty()) centre(sc, viewer, n, trick_, -1);
        else if (!lastTrick_.empty()) centre(sc, viewer, n, lastTrick_, lastWinner_);

        if (seated) {
            const auto shown = sortedHand(hands_[static_cast<size_t>(viewer)]);
            std::function<bool(Card)> playable;
            if (phase_ == kPlaying && viewer == turn_) {
                const auto legal = legalPlays(viewer);
                playable = [legal](Card c) { return hasCard(legal, c); };
            }
            const bool choosing = phase_ == kPassing && passes_[static_cast<size_t>(viewer)].empty();
            sc.zones.push_back(handZone(shown, playable, choosing ? sel : std::vector<Pick>{}));
        }

        switch (phase_) {
        case kPassing:
            if (seated && passes_[static_cast<size_t>(viewer)].empty()) {
                sc.prompt = "Choose three cards to pass " + passName() + " to " + seatName((viewer + passOffset_) % n) + ".";
                sc.buttons.push_back({kBtnPass, "Pass cards", sel.size() == 3});
            } else {
                sc.prompt = "Waiting for the others to pass.";
            }
            break;
        case kPlaying:
            if (seated && viewer == turn_) sc.prompt = trick_.empty() ? "Your lead: any card." : "Your turn: follow suit if you can.";
            else sc.prompt = "Waiting for " + seatName(turn_) + ".";
            break;
        case kOver: sc.prompt = resultText(); break;
        }

        sc.sidebar.push_back("Hand " + std::to_string(handNo_) + "   (game to " + std::to_string(limit()) + ")");
        sc.sidebar.push_back("Passing: " + (passOffset_ == 0 ? std::string("none") : "three cards " + passName()));
        sc.sidebar.push_back("Dealer: " + seatName(dealer_));
        for (const std::string& l : penaltyLines()) sc.sidebar.push_back(l);
        sc.sidebar.push_back("");
        for (int s : standings())
            sc.sidebar.push_back(seatName(s) + ": " + std::to_string(scores_[static_cast<size_t>(s)]));
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer < 0 || viewer >= seats()) return r;
        const auto shown = sortedHand(hands_[static_cast<size_t>(viewer)]);
        if (p.kind == Pick::CardPick && p.zone == kZoneHand && p.index >= 0 && p.index < static_cast<int>(shown.size())) {
            if (phase_ == kPassing && passes_[static_cast<size_t>(viewer)].empty()) {
                toggle(sel, p, 3);
            } else if (phase_ == kPlaying && viewer == turn_) {
                const Action a{kPlay, viewer, {shown[static_cast<size_t>(p.index)]}};
                if (isLegal(a)) {
                    r.act = true;
                    r.action = a;
                    sel.clear();
                }
            }
        } else if (p.kind == Pick::ButtonPick && p.button == kBtnPass) {
            const auto cards = selectedCards(sel, kZoneHand, shown);
            const Action a{kPass, viewer, cards};
            if (cards.size() == 3 && isLegal(a)) {
                r.act = true;
                r.action = a;
                sel.clear();
            }
        }
        return r;
    }

protected:
    void doApply(const Action& a) override {
        const int n = seats();
        auto& hand = hands_[static_cast<size_t>(a.seat)];
        if (a.type == kPass) {
            const std::vector<Card> c(a.args.begin(), a.args.end());
            removeCards(hand, c);
            passes_[static_cast<size_t>(a.seat)] = c;
            note(seatName(a.seat) + " has chosen three cards to pass.");
            for (const auto& p : passes_)
                if (p.empty()) return;
            for (int s = 0; s < n; ++s) {
                const int to = (s + passOffset_) % n;
                auto& p = passes_[static_cast<size_t>(s)];
                for (Card x : p) hands_[static_cast<size_t>(to)].push_back(x);
                sent_[static_cast<size_t>(s)] = p;
                note("You passed " + listCards(p) + " to " + seatName(to) + ".", s);
                note(seatName(s) + " passed you " + listCards(p) + ".", to);
                p.clear();
            }
            note("Everyone has passed. " + seatName(turn_) + " leads.");
            phase_ = kPlaying;
            return;
        }
        const Card c = a.args[0];
        removeCards(hand, {c});
        note(seatName(a.seat) + " plays the " + cardName(c) + ".");
        noteFollow(a.seat, c, kNoTrump);
        trick_.push_back({a.seat, c});
        if (static_cast<int>(trick_.size()) < n) {
            turn_ = (turn_ + 1) % n;
            return;
        }
        const int w = tricks::winner(trick_, kNoTrump);
        int pts = 0;
        for (const Play& p : trick_) {
            played_ |= tricks::bit(p.second);
            if (cardPoints(p.second) != 0) taken_[static_cast<size_t>(w)].push_back(p.second);
            pts += cardPoints(p.second);
        }
        ++gameTricks_[static_cast<size_t>(w)];
        std::string got;
        for (const Play& p : trick_)
            if (p.second == kQS) got = " - and Black Maria herself";
        note(seatName(w) + " takes the trick" +
             (pts ? " (" + std::to_string(pts) + (pts == 1 ? " point" : " points") + got + ")." : "."));
        lastTrick_ = trick_;
        lastWinner_ = w;
        trick_.clear();
        turn_ = w;
        if (hands_[static_cast<size_t>(w)].empty()) endHand();
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // Other hands and their chosen passes are unknown, except the cards
        // this seat passed (still in the receiver's hand unless played).
        const int n = seats();
        const auto& known = sent_[static_cast<size_t>(seat)];
        const int to = (seat + passOffset_) % n;
        std::vector<std::vector<Card*>> slots(static_cast<size_t>(n));
        for (int s = 0; s < n; ++s) {
            if (s == seat) continue;
            for (Card& c : hands_[static_cast<size_t>(s)])
                if (!(s == to && hasCard(known, c))) slots[static_cast<size_t>(s)].push_back(&c);
            for (Card& c : passes_[static_cast<size_t>(s)]) slots[static_cast<size_t>(s)].push_back(&c);
        }
        shuffleHidden(slots, kNoTrump, rng);
    }

    Action normalAction(int seat, tabletop::Rng& rng) const override {
        if (phase_ == kPassing) return {kPass, seat, choosePass(seat, 2)};
        return {kPlay, seat, {heuristicPlay(seat, 2, rng)}};
    }
    long long handValue(int seat) const override {
        long long mine = 0, others = 0;
        for (int s = 0; s < seats(); ++s) (s == seat ? mine : others) += lastGain_[static_cast<size_t>(s)];
        return others - mine * (seats() - 1);
    }

private:
    std::vector<std::vector<Card>> passes_, sent_, taken_;
    std::vector<int> scores_, lastGain_;
    Phase phase_ = kPassing;
    int dealer_ = 0, handNo_ = 0, passOffset_ = 0;

    int scheme() const { return std::clamp(setup_.opt(kOptScoring), 0, 2); }
    int limit() const {
        static const int v[] = {100, 50, 150};
        return v[std::clamp(setup_.opt(kOptLength), 0, 2)] * (scheme() == 2 ? 5 : 1);
    }

    int cardPoints(Card c) const {
        const int r = rankOf(c);
        if (suitOf(c) == kHearts) {
            if (scheme() != 2) return 1;
            return r == kAce ? 15 : std::min(r, 10);
        }
        if (c == kQS) return scheme() == 2 ? 25 : 13;
        if (scheme() == 0 && c == kKS) return 10;
        if (scheme() == 0 && c == kAS) return 7;
        return 0;
    }
    int handPoints(int s) const {
        int p = 0;
        for (Card c : taken_[static_cast<size_t>(s)]) p += cardPoints(c);
        return p;
    }

    std::string penaltyText() const {
        switch (scheme()) {
        case 1: return "Each heart you take in a trick costs 1 point and the Queen of Spades (Black Maria) 13.";
        case 2: return "Hearts cost their face value (2 to 10), the Jack, Queen and King of Hearts 10 each, the Ace "
                       "of Hearts 15, and the Queen of Spades (Black Maria) 25.";
        default: return "Each heart you take in a trick costs 1 point, the Queen of Spades (Black Maria) 13, the "
                        "King of Spades 10 and the Ace of Spades 7.";
        }
    }
    std::vector<std::string> penaltyLines() const {
        switch (scheme()) {
        case 1: return {"Hearts 1 each, Queen of Spades 13"};
        case 2: return {"Hearts: face value, J Q K 10, A 15", "Queen of Spades 25"};
        default: return {"Hearts 1 each, Queen of Spades 13", "King of Spades 10, Ace of Spades 7"};
        }
    }

    std::string passName() const {
        if (passOffset_ == 1) return "to the left";
        return "to the right";
    }

    void init() {
        const int n = seats();
        scores_.assign(static_cast<size_t>(n), 0);
        lastGain_.assign(static_cast<size_t>(n), 0);
        const int mode = setup_.opt(kOptPassing);
        passOffset_ = mode == 2 ? 0 : mode == 1 ? 1 : n - 1;
    }

    // The low cards taken out so that the pack deals evenly.
    std::vector<Card> removed() const {
        const Card c2 = makeCard(kClubs, 2), d2 = makeCard(kDiamonds, 2), c3 = makeCard(kClubs, 3),
                   d3 = makeCard(kDiamonds, 3);
        switch (seats()) {
        case 3: return {c2};
        case 5: return {c2, d2};
        case 6: return {c2, d2, c3, d3};
        case 7: return {c2, d2, c3};
        default: return {};
        }
    }

    void startHand() {
        const int n = seats();
        ++handNo_;
        dealer_ = (dealer_ + 1) % n;
        std::vector<Card> deck = makeDeck();
        removeCards(deck, removed());
        rng_.shuffle(deck);
        hands_.assign(static_cast<size_t>(n), {});
        passes_.assign(static_cast<size_t>(n), {});
        sent_.assign(static_cast<size_t>(n), {});
        taken_.assign(static_cast<size_t>(n), {});
        for (size_t i = 0; i < deck.size(); ++i) hands_[(static_cast<size_t>(dealer_) + 1 + i) % static_cast<size_t>(n)].push_back(deck[i]);
        trick_.clear();
        lastTrick_.clear();
        lastWinner_ = -1;
        played_ = 0;
        voids_.assign(static_cast<size_t>(n), 0);
        turn_ = (dealer_ + 1) % n;
        phase_ = passOffset_ == 0 ? kPlaying : kPassing;
        note("Hand " + std::to_string(handNo_) + ": " + seatName(dealer_) + " deals " +
             std::to_string(deck.size() / static_cast<size_t>(n)) + " cards each.");
    }

    std::vector<Card> legalPlays(int seat) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        if (trick_.empty()) return hand;
        return tricks::mayFollow(hand, suitOf(trick_[0].second), kNoTrump);
    }

    void endHand() {
        ++handsDone_;
        const int n = seats();
        std::ostringstream sum;
        sum << "End of hand " << handNo_ << "\n\n";
        for (int s = 0; s < n; ++s) {
            const int p = handPoints(s);
            lastGain_[static_cast<size_t>(s)] = p;
            scores_[static_cast<size_t>(s)] += p;
            sum << seatName(s) << ":  +" << p;
            if (hasCard(taken_[static_cast<size_t>(s)], kQS)) sum << " (took Black Maria)";
            sum << "   total " << scores_[static_cast<size_t>(s)] << "\n";
            note(seatName(s) + " takes " + std::to_string(p) + (p == 1 ? " point" : " points") + " this hand, " +
                 std::to_string(scores_[static_cast<size_t>(s)]) + " in all.");
        }
        const int top = *std::max_element(scores_.begin(), scores_.end());
        const int low = *std::min_element(scores_.begin(), scores_.end());
        const int lows = static_cast<int>(std::count(scores_.begin(), scores_.end(), low));
        if (top >= limit() && lows == 1) {
            phase_ = kOver;
            sum << "\n" << resultText();
            note(resultText());
            notePause(sum.str());
            return;
        }
        if (top >= limit()) sum << "\nThe lowest score is tied: one more hand.";
        notePause(sum.str());
        startHand();
    }

    // With six or seven players the top row starts at the sidebar's edge:
    // spread its seats over the free width instead.
    void spreadTopRow(Scene& sc) const {
        if (seats() < 6) return;
        std::vector<SeatTag*> top;
        for (SeatTag& t : sc.tags)
            if (t.y < 150) top.push_back(&t);
        const int k = static_cast<int>(top.size());
        for (int i = 0; i < k; ++i) {
            const float x = k == 1 ? kScreenW / 2 : 400 + (980 - 400) * static_cast<float>(i) / static_cast<float>(k - 1);
            const float dx = x - top[static_cast<size_t>(i)]->x;
            top[static_cast<size_t>(i)]->x = x;
            for (Zone& z : sc.zones)
                if (z.id == kZoneOpponent + top[static_cast<size_t>(i)]->seat) z.x += dx;
        }
    }

    // ---- Computer players -----------------------------------------------------

    // Not yet played and not in this seat's hand.
    bool stillOut(int seat, Card c) const {
        if (hasCard(hands_[static_cast<size_t>(seat)], c) || tricks::inMask(played_, c)) return false;
        for (const Play& p : trick_)
            if (p.second == c) return false;
        return true;
    }

    std::vector<int> choosePass(int seat, int level) const {
        auto hand = hands_[static_cast<size_t>(seat)];
        int count[4] = {};
        for (Card c : hand) ++count[suitOf(c) & 3];
        const int lowSpades = [&] {
            int k = 0;
            for (Card c : hand) k += suitOf(c) == kSpades && rankOf(c) < kQueen;
            return k;
        }();
        auto danger = [&](Card c) {
            const int r = rankOf(c), su = suitOf(c);
            if (level <= 1) return r * 10 + su;
            // High spades are safe behind enough low ones.
            if (c == kQS) return lowSpades >= 4 ? 30 : 1000;
            if (su == kSpades && r > kQueen) return lowSpades >= 4 ? 25 : 700 + cardPoints(c) * 10 + r;
            int d = r * 10;
            if (su == kHearts) d += 30 + cardPoints(c) * 3 + r * 3;
            if (su != kSpades && count[su] <= 2) d += 60; // void a short suit
            return d;
        };
        std::stable_sort(hand.begin(), hand.end(), [&](Card a, Card b) { return danger(a) > danger(b); });
        return {hand[0], hand[1], hand[2]};
    }

    Card heuristicPlay(int seat, int level, tabletop::Rng& rng) const {
        const auto legal = legalPlays(seat);
        const auto& hand = hands_[static_cast<size_t>(seat)];
        if (legal.size() == 1) return legal[0];
        auto lowest = [](const std::vector<Card>& v) {
            return *std::min_element(v.begin(), v.end(), [](Card a, Card b) { return rankOf(a) < rankOf(b); });
        };
        auto highest = [](const std::vector<Card>& v) {
            return *std::max_element(v.begin(), v.end(), [](Card a, Card b) { return rankOf(a) < rankOf(b); });
        };
        if (level <= 1) {
            // A beginner: often any card; otherwise low when following, high when void.
            if (rng.below(10) < 3) return legal[static_cast<size_t>(rng.below(static_cast<int>(legal.size())))];
            if (!trick_.empty() && suitOf(legal[0]) != suitOf(trick_[0].second)) return highest(legal);
            return lowest(legal);
        }
        int count[4] = {};
        for (Card c : hand) ++count[suitOf(c) & 3];
        const bool queenOut = stillOut(seat, kQS);
        const bool bigSpade = hasCard(hand, kQS) || hasCard(hand, kKS) || hasCard(hand, kAS);

        if (trick_.empty()) {
            // Lead low, from short suits; a low spade flushes the Queen when
            // we hold none of the big spades.
            Card best = legal[0];
            int bestScore = 1 << 30;
            for (Card c : legal) {
                int sc = rankOf(c) * 10 + count[suitOf(c) & 3] + cardPoints(c) * 8;
                if (suitOf(c) == kHearts) sc += 10;
                if (suitOf(c) == kSpades && !bigSpade && queenOut && rankOf(c) < kQueen) sc -= 40;
                if (suitOf(c) == kSpades && bigSpade) sc += 60;
                if (sc < bestScore) best = c, bestScore = sc;
            }
            return best;
        }

        const int led = suitOf(trick_[0].second);
        const bool last = static_cast<int>(trick_.size()) == seats() - 1;
        int trickPts = 0;
        for (const Play& p : trick_) trickPts += cardPoints(p.second);
        if (suitOf(legal[0]) == led && tricks::hasSuit(hand, led, kNoTrump)) {
            const Card win = trick_[static_cast<size_t>(tricks::winningIndex(trick_, kNoTrump))].second;
            std::vector<Card> under, safe;
            for (Card c : legal) {
                if (rankOf(c) < rankOf(win)) under.push_back(c);
                if (cardPoints(c) == 0) safe.push_back(c);
            }
            if (!under.empty()) return highest(under); // duck as high as possible
            if (last && trickPts == 0) {
                // We take it anyway: lose the highest card, even a penalty card if nothing is in the trick.
                return safe.empty() ? lowest(legal) : highest(safe);
            }
            // Spades with the Queen still out: don't put the King or Ace on top of her.
            if (led == kSpades && queenOut && !safe.empty()) return lowest(safe);
            return safe.empty() ? lowest(legal) : highest(safe);
        }
        // Can't follow: throw away the most costly card, then high cards of short suits.
        Card best = legal[0];
        int bestScore = -1;
        for (Card c : legal) {
            int sc = cardPoints(c) * 100 + rankOf(c) * 10 + (10 - std::min(count[suitOf(c) & 3], 10));
            if (scheme() == 1 && suitOf(c) == kSpades && rankOf(c) > kQueen && queenOut) sc += 1000;
            if (sc > bestScore) best = c, bestScore = sc;
        }
        return best;
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<BlackMaria>(s); }

} // namespace

namespace classic {
std::unique_ptr<Match> rigBlackMaria(const Setup& s, const Rig& r) { return std::make_unique<BlackMaria>(s, r); }
std::vector<int> blackMariaScores(const Match& m) { return static_cast<const BlackMaria&>(m).scoreList(); }
} // namespace classic

const GameInfo& blackMariaInfo() {
    static const GameInfo info{
        "blackmaria",
        "Black Maria",
        "Trick-taking",
        "Hearts the British way: dodge the Queen of Spades.",
        3,
        7,
        3,
        false,
        {
            {"scoring", "Penalty cards", "Which cards cost points when you take them.",
             {"Hearts, Queen 13, King 10, Ace 7 of Spades", "Hearts and the Queen of Spades", "Spot hearts (game x5)"}, 0},
            {"passing", "Passing", "Which way three cards are passed before each hand.",
             {"Always right", "Always left", "No passing"}, 0},
            {"length", "Game length", "The score that ends the game (five times as much with spot hearts).",
             {"100", "50", "150"}, 0},
        },
        &create,
        10, // tutorialSeed: you lead, holding the Queen and King of Spades with few guards
    };
    return info;
}

} // namespace ct
