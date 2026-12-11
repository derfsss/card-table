// Hearts (docs/rules/hearts.md): 3-5 players, avoid hearts and the Queen of
// Spades. Options for every rule players commonly vary.
#include <algorithm>
#include <sstream>

#include "cards/table.hpp"
#include "families/tricks/trickmatch.hpp"
#include "families/tricks/tricks.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using tricks::Play;

enum Opt { kOptLength, kOptFirstTrick, kOptLeadHearts, kOptQueenBreaks, kOptPassing, kOptMoon, kOptJack };
enum ActType { kPass = 0, kPlay = 1, kMoon = 2 };
enum Phase { kPassing, kPlaying, kMoonChoice, kOver };
enum ButtonId { kBtnPass = 1, kBtnMoonSelf = 2, kBtnMoonOthers = 3 };

constexpr Card kQS = makeCard(kSpades, kQueen);
constexpr Card kJD = makeCard(kDiamonds, kJack);
constexpr Card k2C = makeCard(kClubs, 2);
constexpr Card k3C = makeCard(kClubs, 3);

const tricks::TrickRules kNoTrump{};

class Hearts : public Match {
public:
    explicit Hearts(const Setup& s) : Match(s) {
        const int n = seats();
        scores_.assign(static_cast<size_t>(n), 0);
        startHand();
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Hearts>(*this); }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        std::vector<int> w;
        switch (phase_) {
        case kPassing:
            for (int s = 0; s < seats(); ++s)
                if (passes_[static_cast<size_t>(s)].empty()) w.push_back(s);
            break;
        case kPlaying: w.push_back(turn_); break;
        case kMoonChoice: w.push_back(moonSeat_); break;
        case kOver: break;
        }
        return w;
    }

    bool isLegal(const Action& a) const override {
        if (a.seat < 0 || a.seat >= seats()) return false;
        const auto& hand = hands_[static_cast<size_t>(a.seat)];
        switch (a.type) {
        case kPass: {
            if (phase_ != kPassing || !passes_[static_cast<size_t>(a.seat)].empty() || a.args.size() != 3) return false;
            std::vector<Card> c(a.args.begin(), a.args.end());
            if (c[0] == c[1] || c[0] == c[2] || c[1] == c[2]) return false;
            return hasAll(hand, c);
        }
        case kPlay: {
            if (phase_ != kPlaying || a.seat != turn_ || a.args.size() != 1) return false;
            const auto legal = legalPlays(a.seat);
            return hasCard(legal, a.args[0]);
        }
        case kMoon:
            return phase_ == kMoonChoice && a.seat == moonSeat_ && a.args.size() == 1 && (a.args[0] == 0 || a.args[0] == 1);
        }
        return false;
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (phase_ == kPassing && passes_[static_cast<size_t>(seat)].empty()) {
            const auto& h = hands_[static_cast<size_t>(seat)];
            for (size_t i = 0; i < h.size(); ++i)
                for (size_t j = i + 1; j < h.size(); ++j)
                    for (size_t k = j + 1; k < h.size(); ++k) v.push_back({kPass, seat, {h[i], h[j], h[k]}});
        } else if (phase_ == kPlaying && seat == turn_) {
            for (Card c : legalPlays(seat)) v.push_back({kPlay, seat, {c}});
        } else if (phase_ == kMoonChoice && seat == moonSeat_) {
            v.push_back({kMoon, seat, {0}});
            v.push_back({kMoon, seat, {1}});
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
        const int n = seats();
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Hearts. The aim is to take as FEW points as you can. Each heart you win in a trick "
                     "costs 1 point and the Queen of Spades costs 13. When someone reaches " +
                         std::to_string(limit()) + ", the player with the lowest score wins.",
                     kPointNothing});
        t.push_back({"These are your cards, sorted by suit. Only you can see them.", kZoneHand});
        t.push_back({"The other players sit around the table. You see only the backs of their cards.",
                     kZoneOpponent + (viewer + 1) % n});
        t.push_back({"Each player plays one card into the middle: that is a trick. You must play the same suit as "
                     "the first card if you can. The highest card of that suit wins the trick, and its winner "
                     "leads next.",
                     kPointNothing});
        if (passOffset_ != 0)
            t.push_back({"Before playing, everyone passes three cards. Get rid of danger: the Queen, King and Ace of "
                         "Spades, and high hearts. Click three cards, then press Pass cards.",
                         kZoneHand});
        t.push_back({"The scores and the state of the hand are here.", kPointSidebar});
        t.push_back({"Every move is written here, newest at the bottom.", kPointLog});
        t.push_back({"This line always says what to do now. Rules shows the full rules at any time.", kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        switch (phase_) {
        case kPassing: {
            const int to = (seat + passOffset_) % seats();
            return "Choose three cards to pass " + passName() + " to " + seatName(to) +
                   ". Good cards to pass: the Queen, King or Ace of Spades (the Queen costs 13 points), high hearts, "
                   "and high cards in a suit you hold few of, so you can run out of it and throw bad cards "
                   "later. Click a card to pick it, click again to put it back, then press Pass cards.";
        }
        case kMoonChoice:
            return "You took every heart and the Queen: you shot the moon! Instead of 26 points for you, choose: "
                   "take 26 off your own score, or add 26 to everyone else's.";
        case kOver: return resultText();
        case kPlaying: break;
        }
        if (trick_.empty()) {
            if (tricksPlayed_ == 0)
                return "You hold the " + cardName(openingCard()) + ", so you lead it to start the hand. "
                       "Click it to play it.";
            std::string t = "You won the last trick, so you lead. Any suit you like";
            if (!broken_ && !leadAnyTime()) {
                bool onlyHearts = true;
                for (Card c : hand) onlyHearts = onlyHearts && suitOf(c) == kHearts;
                t += onlyHearts ? " - you only have hearts, so you may lead one."
                                : ", but not a heart: hearts are not broken yet (nobody has played one).";
            } else {
                t += ".";
            }
            return t + " Leading a low card is safest: someone else will probably win the trick.";
        }
        const Card led = trick_.front().second;
        const int suit = suitOf(led);
        bool have = false;
        for (Card c : hand) have = have || suitOf(c) == suit;
        const Card win = trick_[static_cast<size_t>(tricks::winningIndex(trick_, kNoTrump))].second;
        int trickPts = 0;
        for (const auto& pl : trick_) trickPts += cardPoints(pl.second);
        std::string t = "The trick was led with the " + cardName(led) + ". ";
        if (have) {
            t += "You have " + std::string(suit == kClubs ? "clubs" : suit == kDiamonds ? "diamonds"
                                                           : suit == kHearts ? "hearts" : "spades") +
                 ", so you must play one (the others are greyed out). The " + cardName(win) +
                 " is winning so far: play lower than it to let someone else take the trick";
            t += trickPts > 0 ? " - this trick has points in it." : ".";
            if (static_cast<int>(trick_.size()) == seats() - 1 && trickPts == 0)
                t += " You play last and there are no points in it, so winning it with a high card is safe.";
        } else {
            t += "You have none of that suit, so you may play any card. Now is the time to throw away the Queen "
                 "of Spades or a heart: someone else takes it!";
            if (tricksPlayed_ == 0 && setup_.opt(kOptFirstTrick) == 0)
                t += " (Except on the first trick: no points may be played then.)";
        }
        return t;
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        switch (phase_) {
        case kPassing: return {kPass, seat, choosePass(seat, level)};
        case kMoonChoice: return {kMoon, seat, {chooseMoon(seat)}};
        case kPlaying: break;
        case kOver: return {};
        }
        const auto legal = legalPlays(seat);
        if (legal.size() == 1 || level <= 2) return {kPlay, seat, {heuristicPlay(seat, level)}};
        return {kPlay, seat, {searchPlay(seat, legal, rng)}};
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
            if (phase_ != kPassing && pts != 0) l += "  (hand " + std::to_string(pts) + ")";
            if (phase_ == kPassing && !passes_[static_cast<size_t>(s)].empty()) l += "  - passed";
            line2[static_cast<size_t>(s)] = l;
        }
        addTable(sc, viewer, n, counts, line2, waitingOn());

        // Five seats: cards placed towards their players overlap, so a row.
        auto centre = n >= 5 ? &tricks::addCentreRow : &addCentre;
        if (!trick_.empty()) centre(sc, viewer, n, trick_, -1);
        else if (!lastTrick_.empty()) centre(sc, viewer, n, lastTrick_, lastWinner_);

        if (seated) {
            const auto shown = sortedHand(hands_[static_cast<size_t>(viewer)]);
            std::function<bool(Card)> playable;
            if (phase_ == kPlaying && viewer == turn_) {
                const auto legal = legalPlays(viewer);
                playable = [legal](Card c) { return hasCard(legal, c); };
            }
            sc.zones.push_back(handZone(shown, playable, sel));
        }

        const std::string dir = passName();
        switch (phase_) {
        case kPassing:
            if (seated && passes_[static_cast<size_t>(viewer)].empty()) {
                const int to = (viewer + passOffset_) % n;
                sc.prompt = "Choose three cards to pass " + dir + " to " + seatName(to) + ".";
                sc.buttons.push_back({kBtnPass, "Pass cards", sel.size() == 3});
            } else {
                sc.prompt = "Waiting for the others to pass.";
            }
            break;
        case kPlaying:
            if (seated && viewer == turn_) {
                if (trick_.empty() && tricksPlayed_ == 0) sc.prompt = "You lead: play the " + cardName(openingCard()) + ".";
                else if (trick_.empty()) sc.prompt = broken_ || leadAnyTime() ? "Your lead." : "Your lead (hearts are not broken yet).";
                else sc.prompt = "Your turn: follow suit if you can.";
            } else {
                sc.prompt = "Waiting for " + seatName(turn_) + ".";
            }
            break;
        case kMoonChoice:
            if (seated && viewer == moonSeat_) {
                sc.prompt = "You shot the moon! Choose:";
                sc.buttons.push_back({kBtnMoonSelf, "Take 26 off my score"});
                sc.buttons.push_back({kBtnMoonOthers, "Add 26 to everyone else"});
            } else {
                sc.prompt = seatName(moonSeat_) + " shot the moon and is choosing how to score it.";
            }
            break;
        case kOver: sc.prompt = resultText(); break;
        }

        sc.sidebar.push_back("Hand " + std::to_string(handNo_) + "   (game to " + std::to_string(limit()) + ")");
        sc.sidebar.push_back("Passing: " + (passOffset_ == 0 ? std::string("none this hand") : dir));
        sc.sidebar.push_back(broken_ ? "Hearts are broken" : "Hearts not broken");
        sc.sidebar.push_back("Hearts 1 each, Queen of Spades 13");
        if (jackOn()) sc.sidebar.push_back("Jack of Diamonds -10");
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
            const Card c = shown[static_cast<size_t>(p.index)];
            if (phase_ == kPassing && passes_[static_cast<size_t>(viewer)].empty()) {
                toggle(sel, p, 3);
            } else if (phase_ == kPlaying && viewer == turn_) {
                const Action a{kPlay, viewer, {c}};
                if (isLegal(a)) {
                    r.act = true;
                    r.action = a;
                    sel.clear();
                }
            }
        } else if (p.kind == Pick::ButtonPick) {
            if (p.button == kBtnPass) {
                const auto cards = selectedCards(sel, kZoneHand, shown);
                const Action a{kPass, viewer, cards};
                if (cards.size() == 3 && isLegal(a)) {
                    r.act = true;
                    r.action = a;
                    sel.clear();
                }
            } else if (p.button == kBtnMoonSelf || p.button == kBtnMoonOthers) {
                const Action a{kMoon, viewer, {p.button == kBtnMoonSelf ? 0 : 1}};
                if (isLegal(a)) r.act = true, r.action = a;
            }
        }
        return r;
    }

protected:
    void doApply(const Action& a) override {
        const int n = seats();
        auto& hand = hands_[static_cast<size_t>(a.seat)];
        switch (a.type) {
        case kPass: {
            std::vector<Card> c(a.args.begin(), a.args.end());
            removeCards(hand, c);
            passes_[static_cast<size_t>(a.seat)] = c;
            say(seatName(a.seat) + " has chosen cards to pass.");
            bool all = true;
            for (const auto& p : passes_) all = all && !p.empty();
            if (!all) return;
            for (int s = 0; s < n; ++s) {
                const int to = (s + passOffset_) % n;
                auto& p = passes_[static_cast<size_t>(s)];
                for (Card x : p) hands_[static_cast<size_t>(to)].push_back(x);
                sent_[static_cast<size_t>(s)] = p;
                say("You passed " + listCards(p) + " to " + seatName(to) + ".", s);
                say(seatName(s) + " passed you " + listCards(p) + ".", to);
                p.clear();
            }
            beginPlay();
            return;
        }
        case kPlay: {
            const Card c = a.args[0];
            removeCards(hand, {c});
            trick_.push_back({a.seat, c});
            say(seatName(a.seat) + " plays the " + cardName(c) + ".");
            if (suitOf(c) == kHearts && !broken_) {
                broken_ = true;
                say("Hearts are broken.");
            }
            if (c == kQS && setup_.opt(kOptQueenBreaks) == 1) broken_ = true;
            if (static_cast<int>(trick_.size()) < n) {
                turn_ = (turn_ + 1) % n;
                return;
            }
            const int w = tricks::winner(trick_, kNoTrump);
            int pts = 0;
            for (const Play& pl : trick_) {
                if (scoring(pl.second)) taken_[static_cast<size_t>(w)].push_back(pl.second);
                pts += cardPoints(pl.second);
            }
            say(seatName(w) + " takes the trick" + (pts ? " (" + countOf(pts, "point") + ")." : "."));
            lastTrick_ = trick_;
            lastWinner_ = w;
            trick_.clear();
            ++tricksPlayed_;
            turn_ = w;
            if (hands_[static_cast<size_t>(w)].empty()) endHand();
            return;
        }
        case kMoon: finishHand(a.args[0]); return;
        }
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // Everything in other hands and their unrevealed passes is unknown,
        // except the cards this seat passed (still in the receiver's hand).
        const auto& known = sent_[static_cast<size_t>(seat)];
        const int to = (seat + passOffset_) % seats();
        std::vector<Card*> slots;
        for (int s = 0; s < seats(); ++s) {
            if (s == seat) continue;
            for (Card& c : hands_[static_cast<size_t>(s)])
                if (!(s == to && hasCard(known, c))) slots.push_back(&c);
            for (Card& c : passes_[static_cast<size_t>(s)]) slots.push_back(&c);
        }
        shuffleSlots(slots, rng);
    }

private:
    // ---- State --------------------------------------------------------------
    std::vector<std::vector<Card>> hands_, passes_, sent_, taken_;
    std::vector<int> scores_;
    std::vector<Play> trick_, lastTrick_;
    int lastWinner_ = -1;
    Phase phase_ = kPassing;
    int handNo_ = 0, turn_ = 0, tricksPlayed_ = 0, passOffset_ = 0, moonSeat_ = -1;
    bool broken_ = false;

    int limit() const {
        static const int v[] = {100, 50, 150};
        return v[std::clamp(setup_.opt(kOptLength), 0, 2)];
    }
    bool leadAnyTime() const { return setup_.opt(kOptLeadHearts) == 1; }
    bool jackOn() const { return setup_.opt(kOptJack) == 1; }
    bool scoring(Card c) const { return suitOf(c) == kHearts || c == kQS || (jackOn() && c == kJD); }
    int cardPoints(Card c) const {
        if (suitOf(c) == kHearts) return 1;
        if (c == kQS) return 13;
        if (jackOn() && c == kJD) return -10;
        return 0;
    }
    int handPoints(int s) const {
        int p = 0;
        for (Card c : taken_[static_cast<size_t>(s)]) p += cardPoints(c);
        return p;
    }
    Card openingCard() const { return seats() == 5 ? k3C : k2C; }

    static std::string listCards(const std::vector<Card>& cs) {
        std::string s;
        for (size_t i = 0; i < cs.size(); ++i) s += (i ? (i + 1 == cs.size() ? " and " : ", ") : "") + cardName(cs[i]);
        return s;
    }

    std::string passName() const {
        const int n = seats();
        if (passOffset_ == 1) return "left";
        if (passOffset_ == n - 1) return "right";
        if (passOffset_ == 2 && n == 4) return "across";
        return "none";
    }

    void startHand() {
        const int n = seats();
        ++handNo_;
        std::vector<Card> deck = makeDeck();
        if (n == 3) removeCards(deck, {makeCard(kDiamonds, 2)});
        if (n == 5) removeCards(deck, {k2C, makeCard(kDiamonds, 2)}); // 50 cards, 10 each
        rng_.shuffle(deck);
        hands_.assign(static_cast<size_t>(n), {});
        passes_.assign(static_cast<size_t>(n), {});
        sent_.assign(static_cast<size_t>(n), {});
        taken_.assign(static_cast<size_t>(n), {});
        for (size_t i = 0; i < deck.size(); ++i) hands_[i % static_cast<size_t>(n)].push_back(deck[i]);
        trick_.clear();
        lastTrick_.clear();
        lastWinner_ = -1;
        tricksPlayed_ = 0;
        broken_ = false;
        moonSeat_ = -1;
        // Passing direction for this hand.
        const int mode = setup_.opt(kOptPassing);
        if (mode == 2) passOffset_ = 0;
        else if (mode == 1) passOffset_ = 1;
        else if (n == 4) {
            static const int cycle[] = {1, 3, 2, 0};
            passOffset_ = cycle[(handNo_ - 1) % 4];
        } else {
            const int cycle[] = {1, n - 1, 0};
            passOffset_ = cycle[(handNo_ - 1) % 3];
        }
        say("Hand " + std::to_string(handNo_) + " is dealt.");
        if (passOffset_ == 0) beginPlay();
        else phase_ = kPassing;
    }

    void beginPlay() {
        phase_ = kPlaying;
        for (int s = 0; s < seats(); ++s)
            if (hasCard(hands_[static_cast<size_t>(s)], openingCard())) turn_ = s;
    }

    std::vector<Card> legalPlays(int seat) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        if (trick_.empty()) {
            if (tricksPlayed_ == 0) return hasCard(hand, openingCard()) ? std::vector<Card>{openingCard()} : hand;
            if (broken_ || leadAnyTime()) return hand;
            std::vector<Card> v;
            for (Card c : hand)
                if (suitOf(c) != kHearts) v.push_back(c);
            return v.empty() ? hand : v;
        }
        auto v = tricks::mayFollow(hand, suitOf(trick_[0].second), kNoTrump);
        if (tricksPlayed_ == 0 && setup_.opt(kOptFirstTrick) == 0) {
            std::vector<Card> safe;
            for (Card c : v)
                if (suitOf(c) != kHearts && c != kQS) safe.push_back(c);
            if (!safe.empty()) v = safe;
        }
        return v;
    }

    void endHand() {
        const int n = seats();
        moonSeat_ = -1;
        for (int s = 0; s < n; ++s) {
            int hearts = 0;
            bool queen = false;
            for (Card c : taken_[static_cast<size_t>(s)]) {
                hearts += suitOf(c) == kHearts;
                queen = queen || c == kQS;
            }
            if (hearts == 13 && queen) moonSeat_ = s;
        }
        if (moonSeat_ >= 0 && setup_.opt(kOptMoon) == 0) {
            phase_ = kMoonChoice;
            say(seatName(moonSeat_) + " shot the moon!");
            return;
        }
        finishHand(setup_.opt(kOptMoon) == 2 ? 1 : 0);
    }

    // moonChoice: 0 = 26 off the shooter's score, 1 = 26 onto everyone else's.
    void finishHand(int moonChoice) {
        const int n = seats();
        std::vector<int> pts(static_cast<size_t>(n));
        for (int s = 0; s < n; ++s) pts[static_cast<size_t>(s)] = handPoints(s);
        if (moonSeat_ >= 0) {
            const int jack = jackOn() && hasCard(taken_[static_cast<size_t>(moonSeat_)], kJD) ? -10 : 0;
            for (int s = 0; s < n; ++s) {
                const int other = jackOn() && hasCard(taken_[static_cast<size_t>(s)], kJD) ? -10 : 0;
                if (s == moonSeat_) pts[static_cast<size_t>(s)] = (moonChoice == 0 ? -26 : 0) + jack;
                else pts[static_cast<size_t>(s)] = (moonChoice == 1 ? 26 : 0) + other;
            }
            say(seatName(moonSeat_) + (moonChoice == 0 ? " takes 26 off their score." : " adds 26 to everyone else."));
        }
        std::ostringstream sum;
        sum << "End of hand " << handNo_ << (moonSeat_ >= 0 ? ": " + seatName(moonSeat_) + " shot the moon!" : "") << "\n\n";
        for (int s = 0; s < n; ++s) {
            scores_[static_cast<size_t>(s)] += pts[static_cast<size_t>(s)];
            const int p = pts[static_cast<size_t>(s)];
            sum << seatName(s) << ":  " << (p > 0 ? "+" : "") << p << "   total " << scores_[static_cast<size_t>(s)] << "\n";
        }
        const int top = *std::max_element(scores_.begin(), scores_.end());
        const int low = *std::min_element(scores_.begin(), scores_.end());
        const int lows = static_cast<int>(std::count(scores_.begin(), scores_.end(), low));
        if (top >= limit() && lows == 1) {
            phase_ = kOver;
            sum << "\n" << resultText();
            say(resultText());
            pause(sum.str());
            return;
        }
        if (top >= limit()) sum << "\nThe lowest score is tied: one more hand.";
        pause(sum.str());
        startHand();
    }

    // ---- Computer players -----------------------------------------------------

    std::vector<int> choosePass(int seat, int level) const {
        auto hand = hands_[static_cast<size_t>(seat)];
        int count[4] = {};
        for (Card c : hand) ++count[suitOf(c) & 3];
        auto danger = [&](Card c) {
            const int r = rankOf(c), su = suitOf(c);
            if (level <= 1) return r * 10 + su;
            if (c == kQS) return count[kSpades] >= 5 ? 20 : 1000;
            if (su == kSpades && r > kQueen) return count[kSpades] >= 5 ? 15 : 800 + r;
            int d = r * 10;
            if (su == kHearts) d += 40 + r * 5;
            if (su != kSpades && count[su] <= 2) d += 60; // void a short suit
            if (c == k2C) d -= 50;
            return d;
        };
        std::stable_sort(hand.begin(), hand.end(), [&](Card a, Card b) { return danger(a) > danger(b); });
        return {hand[0], hand[1], hand[2]};
    }

    int chooseMoon(int seat) const {
        auto value = [&](int choice) {
            std::vector<int> sc = scores_;
            for (int s = 0; s < seats(); ++s) {
                if (s == seat && choice == 0) sc[static_cast<size_t>(s)] -= 26;
                if (s != seat && choice == 1) sc[static_cast<size_t>(s)] += 26;
            }
            const int mine = sc[static_cast<size_t>(seat)];
            int minOther = 1 << 30, top = -(1 << 30);
            for (int s = 0; s < seats(); ++s) {
                top = std::max(top, sc[static_cast<size_t>(s)]);
                if (s != seat) minOther = std::min(minOther, sc[static_cast<size_t>(s)]);
            }
            if (top >= limit()) return mine < minOther ? 100000 : -100000;
            return minOther - mine;
        };
        return value(1) > value(0) ? 1 : 0;
    }

    bool queenOut(int seat) const {
        // The Queen of Spades has not been played and is not in this hand.
        if (hasCard(hands_[static_cast<size_t>(seat)], kQS)) return false;
        for (const auto& t : taken_)
            if (hasCard(t, kQS)) return false;
        for (const Play& p : trick_)
            if (p.second == kQS) return false;
        return true;
    }

    Card heuristicPlay(int seat, int level) const {
        const auto legal = legalPlays(seat);
        const auto& hand = hands_[static_cast<size_t>(seat)];
        if (legal.size() == 1) return legal[0];
        auto lowest = [&](const std::vector<Card>& v) {
            return *std::min_element(v.begin(), v.end(), [](Card a, Card b) { return rankOf(a) < rankOf(b); });
        };
        auto highest = [&](const std::vector<Card>& v) {
            return *std::max_element(v.begin(), v.end(), [](Card a, Card b) { return rankOf(a) < rankOf(b); });
        };
        int count[4] = {};
        for (Card c : hand) ++count[suitOf(c) & 3];

        if (trick_.empty()) {
            if (level <= 1) return lowest(legal);
            // Lead low, from short suits; low spades flush out the Queen when
            // we hold no high spade.
            const bool highSpade = hasCard(hand, kQS) || hasCard(hand, makeCard(kSpades, kKing)) ||
                                   hasCard(hand, makeCard(kSpades, kAce));
            Card best = legal[0];
            int bestScore = 1 << 30;
            for (Card c : legal) {
                int sc = rankOf(c) * 10 + count[suitOf(c) & 3];
                if (suitOf(c) == kHearts) sc += 30;
                if (suitOf(c) == kSpades && !highSpade && queenOut(seat) && rankOf(c) < kQueen) sc -= 40;
                if (suitOf(c) == kSpades && highSpade) sc += 60;
                if (sc < bestScore) best = c, bestScore = sc;
            }
            return best;
        }

        const int led = suitOf(trick_[0].second);
        const bool following = suitOf(legal[0]) == led && tricks::hasSuit(hand, led, kNoTrump);
        if (following) {
            if (level <= 1) return lowest(legal);
            const Card win = trick_[static_cast<size_t>(tricks::winningIndex(trick_, kNoTrump))].second;
            std::vector<Card> under;
            for (Card c : legal)
                if (rankOf(c) < rankOf(win)) under.push_back(c);
            if (!under.empty()) return highest(under); // duck as high as possible
            // We must win: with the highest card we can spare (not the Queen).
            std::vector<Card> noQueen;
            for (Card c : legal)
                if (c != kQS) noQueen.push_back(c);
            const bool last = static_cast<int>(trick_.size()) == seats() - 1;
            if (noQueen.empty()) return legal[0];
            return last ? highest(noQueen) : highest(noQueen);
        }
        // Can't follow: throw away the most dangerous card.
        if (level <= 1) return highest(legal);
        if (hasCard(legal, kQS)) return kQS;
        if (queenOut(seat)) {
            for (int r : {kAce, kKing})
                if (hasCard(legal, makeCard(kSpades, r))) return makeCard(kSpades, r);
        }
        std::vector<Card> hearts;
        for (Card c : legal)
            if (suitOf(c) == kHearts) hearts.push_back(c);
        if (!hearts.empty()) return highest(hearts);
        Card best = legal[0];
        int bestScore = -1;
        for (Card c : legal) {
            const int sc = rankOf(c) * 10 + (10 - std::min(count[suitOf(c) & 3], 10)); // high cards from short suits
            if (sc > bestScore) best = c, bestScore = sc;
        }
        return best;
    }

    // The Expert: try each card against many guesses of the hidden hands,
    // playing the rest of the hand out with the Normal player's choices.
    Card searchPlay(int seat, const std::vector<Card>& legal, tabletop::Rng& rng) const {
        const int sims = std::max(8, 96 / static_cast<int>(legal.size()));
        Card best = legal[0];
        long long bestValue = 1LL << 60;
        for (Card c : legal) {
            long long total = 0;
            for (int k = 0; k < sims; ++k) {
                Hearts sim(*this);
                sim.hideFrom(seat, rng);
                const int hand = sim.handNo_;
                std::vector<int> before = sim.scores_;
                sim.doApplyChecked({kPlay, seat, {c}});
                int guard = 0;
                while (sim.phase_ != kOver && sim.handNo_ == hand && ++guard < 400) {
                    const int who = sim.waitingOn()[0];
                    Action a = sim.phase_ == kMoonChoice ? Action{kMoon, who, {sim.chooseMoon(who)}}
                                                         : Action{kPlay, who, {sim.heuristicPlay(who, 2)}};
                    sim.doApplyChecked(a);
                }
                long long mine = sim.scores_[static_cast<size_t>(seat)] - before[static_cast<size_t>(seat)], others = 0;
                for (int s = 0; s < seats(); ++s)
                    if (s != seat) others += sim.scores_[static_cast<size_t>(s)] - before[static_cast<size_t>(s)];
                total += mine * 3 * (seats() - 1) - others; // own points matter most; others' gains help
            }
            if (total < bestValue) best = c, bestValue = total;
        }
        return best;
    }

    void doApplyChecked(const Action& a) {
        if (isLegal(a)) doApply(a);
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Hearts>(s); }

} // namespace

const GameInfo& heartsInfo() {
    static const GameInfo info{
        "hearts",
        "Hearts",
        "Trick-taking",
        "Avoid taking hearts and the Queen of Spades.",
        3,
        5,
        4,
        false,
        {
            {"length", "Game length", "The score that ends the game.", {"100", "50", "150"}, 0},
            {"firsttrick", "No points on the first trick",
             "Hearts and the Queen of Spades may not be played to the first trick.", {"On", "Off"}, 0},
            {"leadhearts", "Leading hearts", "When a heart may be led.", {"After hearts are broken", "Any time"}, 0},
            {"queenbreaks", "Queen of Spades breaks hearts", "Playing the Queen also lets hearts be led.",
             {"Off", "On"}, 0},
            {"passing", "Passing", "Which way three cards are passed before each hand.",
             {"Standard cycle", "Always left", "No passing"}, 0},
            {"moon", "Shooting the moon", "Scoring when one player takes every heart and the Queen.",
             {"Shooter chooses", "Always -26 to the shooter", "Always +26 to the others"}, 0},
            {"jack", "Jack of Diamonds", "The Jack of Diamonds scores -10 for whoever takes it.", {"Off", "On"}, 0},
        },
        &create,
    };
    return info;
}

} // namespace ct
