// Oh Hell (docs/rules/ohhell.md): 3-7 players bid exactly how many tricks
// they will take; the hands shrink to one card and grow again.
#include <algorithm>
#include <sstream>

#include "cards/table.hpp"
#include "families/tricks/rig.hpp"
#include "families/tricks/trickmatch.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using tricks::Play;

enum Opt { kOptSequence, kOptLargest, kOptHook, kOptScoring, kOptMustTrump };
enum ActType { kBid = 0, kPlay = 1 };
enum Phase { kBidding, kPlaying, kOver };
enum ButtonId { kBtnLess = 10, kBtnBidChosen = 11, kBtnMore = 12, kBtnBid = 100 };
// More bids than fit in a row of buttons (17 cards with three players):
// "-", "Bid N", "+", with N kept in the selection as this pick.
constexpr int kMaxBidButtons = 14, kBidMark = -7;
constexpr int kZoneTrumpCard = 1;

class OhHell : public tricks::TrickMatch {
public:
    explicit OhHell(const Setup& s) : TrickMatch(s) {
        init();
        dealer_ = rng_.below(seats());
        startHand();
    }

    OhHell(const Setup& s, const tricks::Rig& r) : TrickMatch(s) {
        init();
        dealer_ = (r.dealer + seats() - 1) % seats();
        if (r.scores.size() == static_cast<size_t>(seats())) scores_ = r.scores;
        const int size = r.handSize > 0 ? r.handSize : static_cast<int>(r.hands[0].size());
        sizes_.insert(sizes_.begin(), size); // this hand first, then the usual sequence
        startHand();
        hands_ = r.hands;
        turnUp_ = r.turnUp;
        trump_ = turnUp_ == kNoCard ? -1 : suitOf(turnUp_);
        stock_.clear();
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<OhHell>(*this); }
    const std::vector<int>& scoreList() const { return scores_; }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        if (phase_ == kOver) return {};
        return {turn_};
    }

    bool isLegal(const Action& a) const override {
        if (a.seat < 0 || a.seat >= seats() || a.seat != turn_ || a.args.size() != 1) return false;
        if (a.type == kBid) return phase_ == kBidding && bidAllowed(a.seat, a.args[0]);
        if (a.type == kPlay) return phase_ == kPlaying && hasCard(legalPlays(a.seat), a.args[0]);
        return false;
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (phase_ == kOver || seat != turn_) return v;
        if (phase_ == kBidding) {
            for (int b = 0; b <= handSize_; ++b)
                if (bidAllowed(seat, b)) v.push_back({kBid, seat, {b}});
        } else {
            for (Card c : legalPlays(seat)) v.push_back({kPlay, seat, {c}});
        }
        return v;
    }

    std::vector<int> standings() const override {
        std::vector<int> order(static_cast<size_t>(seats()));
        for (int s = 0; s < seats(); ++s) order[static_cast<size_t>(s)] = s;
        std::stable_sort(order.begin(), order.end(),
                         [&](int a, int b) { return scores_[static_cast<size_t>(a)] > scores_[static_cast<size_t>(b)]; });
        return order;
    }

    std::string resultScore(int s) const override { return countOf(scores_[static_cast<size_t>(s)], "point"); }

    std::string resultText() const override {
        const auto st = standings();
        const int top = scores_[static_cast<size_t>(st[0])];
        std::vector<int> tied;
        for (int s : st)
            if (scores_[static_cast<size_t>(s)] == top) tied.push_back(s);
        if (tied.size() > 1) {
            std::string names;
            for (size_t i = 0; i < tied.size(); ++i)
                names += (i ? (i + 1 == tied.size() ? " and " : ", ") : "") + seatName(tied[i]);
            return names + " tie for first with " + std::to_string(top) + " points!";
        }
        return seatName(st[0]) + " wins with " + std::to_string(top) + " points!";
    }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int v = std::max(0, viewer);
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Oh Hell. Everyone plays for themselves. In each hand you bid how many tricks you "
                     "will win, and you score only if you win EXACTLY that many - not one more, not one less. "
                     "There are " + std::to_string(sizes_.size()) +
                         " hands, each with a different number of cards; the highest total at the end wins.",
                     kPointNothing});
        t.push_back({"These are your cards for this hand: " + std::to_string(handSize_) + " of them.", kZoneHand});
        t.push_back({"The other players sit around the table.", kZoneOpponent + (v + 1) % seats()});
        if (turnUp_ != kNoCard)
            t.push_back({"After the deal, the next card is turned face up. Its suit, " + suitWord(trump_) +
                             ", is trumps for this hand: any trump beats any card of another suit.",
                         kZoneTrumpCard});
        t.push_back({"A trick: the leader plays any card, then each player in turn plays one. You must play the "
                     "suit that was led if you can; if you can't, any card will do. The highest trump wins, or if "
                     "there is none, the highest card of the suit led. The winner leads next.",
                     kPointNothing});
        t.push_back({"Scoring: " + scoringText() + " The last bidder (the dealer) may not make the bids add up "
                     "to the number of tricks, so somebody must miss." +
                         std::string(hookOn() ? "" : " (That rule is off in this game.)"),
                     kPointNothing});
        t.push_back({"Each player's bid and tricks won so far are on their name plate.", kPointTags});
        t.push_back({"The scores and the hand number are here.", kPointSidebar});
        t.push_back({"Every bid and trick is written here.", kPointLog});
        t.push_back({"This line says what to do now. To bid, press one of the number buttons above your cards.",
                     kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        if (seat != turn_) return "Waiting for " + seatName(turn_) + ".";
        if (phase_ == kBidding) {
            std::string t = "Bid how many of the " + std::to_string(handSize_) + " tricks you will win - exactly. ";
            t += trump_ >= 0 ? std::string(suitName(trump_)) + " are trumps. " : "There are no trumps this hand. ";
            int sum = 0, made = 0;
            for (int s = 0; s < seats(); ++s)
                if (bids_[static_cast<size_t>(s)] >= 0) sum += bids_[static_cast<size_t>(s)], ++made;
            if (made > 0) t += "The bids so far add up to " + std::to_string(sum) + ". ";
            if (seat == dealer_ && hookOn() && handSize_ - sum >= 0)
                t += "You bid last, so you may not bid " + std::to_string(handSize_ - sum) +
                     ": the bids must not add up to the number of tricks. ";
            return t + "Count the cards that should win on their own: Aces, high trumps, and Kings when the Ace "
                       "may not be out. Zero is a fine bid with a weak hand.";
        }
        const int b = bids_[static_cast<size_t>(seat)], w = taken_[static_cast<size_t>(seat)];
        std::string t = "You bid " + std::to_string(b) + " and have won " + std::to_string(w) + ". ";
        const int want = w < b ? +1 : -1;
        t += w < b ? "You need " + std::to_string(b - w) + " more. "
                   : (w == b ? "You have exactly your bid: try not to win any more tricks. "
                             : "You have already won too many; you can still spoil someone else's bid. ");
        if (mustTrump() && !trick_.empty() && !tricks::hasSuit(hands_[static_cast<size_t>(seat)],
                                                               suitOf(trick_[0].second), rules()))
            t += "In this game a player who can't follow suit must trump if they can. ";
        return t + playHelp(seat, legalPlays(seat), rules(), -1, want);
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        if (phase_ == kBidding) {
            const int b = heuristicBid(seat, level, rng);
            if (level >= 3) {
                std::vector<Action> cands;
                for (int x : {b - 1, b, b + 1})
                    if (bidAllowed(seat, x)) cands.push_back({kBid, seat, {x}});
                return searchBest(seat, cands, 24, rng);
            }
            return {kBid, seat, {b}};
        }
        if (phase_ != kPlaying) return {};
        const auto legal = legalPlays(seat);
        if (level >= 3 && legal.size() > 1) {
            std::vector<Action> cands;
            for (Card c : legal) cands.push_back({kPlay, seat, {c}});
            return searchBest(seat, cands, std::max(8, 120 / static_cast<int>(legal.size())), rng);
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
            const int b = bids_[static_cast<size_t>(s)];
            // Once a seat has bid, its bid and tricks (the scores are in the
            // sidebar): score, bid and tricks together don't fit a plate.
            std::string l = b >= 0 && phase_ != kOver
                                ? "bid " + std::to_string(b) + ", won " + std::to_string(taken_[static_cast<size_t>(s)])
                                : "Score " + std::to_string(scores_[static_cast<size_t>(s)]);
            if (s == dealer_ && phase_ != kOver) l += "  (dealer)";
            line2[static_cast<size_t>(s)] = l;
        }
        addTable(sc, viewer, n, counts, line2, waitingOn());
        spreadTopRow(sc);
        auto centre = n >= 6 ? &tricks::addCentreRow : &addCentre;
        if (!trick_.empty()) centre(sc, viewer, n, trick_, -1);
        else if (!lastTrick_.empty()) centre(sc, viewer, n, lastTrick_, lastWinner_);
        if (turnUp_ != kNoCard) {
            Zone z;
            z.id = kZoneTrumpCard;
            z.lay = Lay::Pile;
            z.x = 975; // clear of the trick, the seats and the boxes
            // Above the bid buttons (up to 14 of them); with six or seven
            // players (at most 8 cards, so a short row of buttons) below the
            // right-hand seat's cards.
            z.y = seats() >= 6 ? 440 : 400;
            z.label = "Trumps";
            z.cards.push_back(SceneCard{turnUp_, true});
            sc.zones.push_back(z);
        }
        if (seated) {
            const auto shown = sortedHand(hands_[static_cast<size_t>(viewer)]);
            std::function<bool(Card)> playable;
            if (phase_ == kPlaying && viewer == turn_) {
                const auto legal = legalPlays(viewer);
                playable = [legal](Card c) { return hasCard(legal, c); };
            }
            sc.zones.push_back(handZone(shown, playable, sel));
        }
        const bool myTurn = seated && viewer == turn_ && phase_ != kOver;
        if (phase_ == kOver) {
            sc.prompt = resultText();
        } else if (phase_ == kBidding) {
            if (myTurn) {
                sc.prompt = "Your bid: how many tricks will you win, exactly?";
                if (handSize_ + 1 <= kMaxBidButtons) {
                    for (int b = 0; b <= handSize_; ++b)
                        sc.buttons.push_back({kBtnBid + b, std::to_string(b), bidAllowed(viewer, b)});
                } else {
                    const int b = chosenBid(sel);
                    sc.buttons.push_back({kBtnLess, "-", b > 0});
                    sc.buttons.push_back({kBtnBidChosen, "Bid " + std::to_string(b), bidAllowed(viewer, b)});
                    sc.buttons.push_back({kBtnMore, "+", b < handSize_});
                }
            } else {
                sc.prompt = "Waiting for " + seatName(turn_) + " to bid.";
            }
        } else {
            sc.prompt = myTurn ? (trick_.empty() ? "Your lead." : "Your turn: follow suit if you can.")
                               : "Waiting for " + seatName(turn_) + ".";
        }
        int sum = 0;
        for (int b : bids_) sum += std::max(0, b);
        sc.sidebar.push_back("Hand " + std::to_string(handIndex_ + 1) + " of " + std::to_string(sizes_.size()) + ": " +
                             std::to_string(handSize_) + (handSize_ == 1 ? " card" : " cards"));
        sc.sidebar.push_back("Trumps: " + std::string(trump_ >= 0 ? suitName(trump_) : "none"));
        // The bids against the tricks: over, under or (with the hook off) even.
        bool allBid = true;
        for (int s = 0; s < n; ++s) allBid = allBid && bids_[static_cast<size_t>(s)] >= 0;
        std::string bidLine = (allBid ? "Bids: " : "Bids so far: ") + std::to_string(sum) + " for " +
                              countOf(handSize_, "trick");
        if (allBid)
            bidLine += sum > handSize_   ? " (" + std::to_string(sum - handSize_) + " over)"
                       : sum < handSize_ ? " (" + std::to_string(handSize_ - sum) + " under)"
                                         : " (even)";
        sc.sidebar.push_back(bidLine);
        sc.sidebar.push_back("");
        for (int s : standings())
            sc.sidebar.push_back(seatName(s) + ": " + std::to_string(scores_[static_cast<size_t>(s)]));
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer < 0 || viewer >= seats() || viewer != turn_ || phase_ == kOver) return r;
        Action a;
        if (phase_ == kPlaying && p.kind == Pick::CardPick && p.zone == kZoneHand) {
            const auto shown = sortedHand(hands_[static_cast<size_t>(viewer)]);
            if (p.index < 0 || p.index >= static_cast<int>(shown.size())) return r;
            a = {kPlay, viewer, {shown[static_cast<size_t>(p.index)]}};
        } else if (phase_ == kBidding && p.kind == Pick::ButtonPick && p.button >= kBtnBid) {
            a = {kBid, viewer, {p.button - kBtnBid}};
        } else if (phase_ == kBidding && p.kind == Pick::ButtonPick && (p.button == kBtnLess || p.button == kBtnMore)) {
            const int b = std::clamp(chosenBid(sel) + (p.button == kBtnMore ? 1 : -1), 0, handSize_);
            sel.clear();
            sel.push_back({Pick::ButtonPick, kBidMark, b, kBidMark});
            return r;
        } else if (phase_ == kBidding && p.kind == Pick::ButtonPick && p.button == kBtnBidChosen) {
            a = {kBid, viewer, {chosenBid(sel)}};
        } else {
            return r;
        }
        if (isLegal(a)) {
            r.act = true;
            r.action = a;
            sel.clear();
        }
        return r;
    }

protected:
    void doApply(const Action& a) override {
        const int n = seats();
        if (a.type == kBid) {
            bids_[static_cast<size_t>(a.seat)] = a.args[0];
            note(seatName(a.seat) + " bids " + std::to_string(a.args[0]) + ".");
            turn_ = (turn_ + 1) % n;
            if (a.seat == dealer_) {
                phase_ = kPlaying;
                turn_ = (dealer_ + 1) % n;
            }
            return;
        }
        const Card c = a.args[0];
        removeCards(hands_[static_cast<size_t>(a.seat)], {c});
        note(seatName(a.seat) + " plays the " + cardName(c) + ".");
        noteFollow(a.seat, c, rules());
        trick_.push_back({a.seat, c});
        if (static_cast<int>(trick_.size()) < n) {
            turn_ = (turn_ + 1) % n;
            return;
        }
        const int w = tricks::winner(trick_, rules());
        ++taken_[static_cast<size_t>(w)];
        note(seatName(w) + " wins the trick.");
        for (const Play& p : trick_) played_ |= tricks::bit(p.second);
        lastTrick_ = trick_;
        lastWinner_ = w;
        trick_.clear();
        turn_ = w;
        if (hands_[static_cast<size_t>(w)].empty()) endHand();
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // Other hands and the undealt cards are unknown (the turn-up is not).
        const int n = seats();
        std::vector<std::vector<Card*>> slots(static_cast<size_t>(n) + 1);
        for (int s = 0; s < n; ++s) {
            if (s == seat) continue;
            for (Card& c : hands_[static_cast<size_t>(s)]) slots[static_cast<size_t>(s)].push_back(&c);
        }
        for (Card& c : stock_) slots[static_cast<size_t>(n)].push_back(&c);
        shuffleHidden(slots, rules(), rng);
    }

    Action normalAction(int seat, tabletop::Rng& rng) const override {
        if (phase_ == kBidding) return {kBid, seat, {heuristicBid(seat, 2, rng)}};
        return {kPlay, seat, {heuristicPlay(seat, 2, rng)}};
    }
    long long handValue(int seat) const override {
        long long mine = 0, others = 0;
        for (int s = 0; s < seats(); ++s)
            (s == seat ? mine : others) += lastGain_[static_cast<size_t>(s)];
        return mine * (seats() - 1) - others;
    }

private:
    std::vector<int> scores_, bids_, taken_, lastGain_, sizes_;
    std::vector<Card> stock_;
    Card turnUp_ = kNoCard;
    int dealer_ = 0, handIndex_ = -1, handSize_ = 0, trump_ = -1;
    Phase phase_ = kBidding;

    bool hookOn() const { return setup_.opt(kOptHook) == 0; }
    bool mustTrump() const { return setup_.opt(kOptMustTrump) == 1; }
    tricks::TrickRules rules() const { return tricks::TrickRules{trump_}; }

    std::string scoringText() const {
        switch (setup_.opt(kOptScoring)) {
        case 1: return "1 point for each trick you win, and 10 more if you win exactly your bid.";
        case 2: return "win exactly your bid and score 10 plus your bid squared (bid 3: 19); miss and lose the "
                       "difference squared (off by 2: -4).";
        default: return "win exactly your bid and score 10 plus your bid (bid 0: 10, bid 3: 13); miss it and "
                        "score nothing.";
        }
    }

    void init() {
        const int n = seats();
        scores_.assign(static_cast<size_t>(n), 0);
        lastGain_.assign(static_cast<size_t>(n), 0);
        int most = n <= 5 ? 10 : n == 6 ? 8 : 7;
        if (setup_.opt(kOptLargest) == 1) most = 7;
        if (setup_.opt(kOptLargest) == 2) most = 52 / n;
        sizes_.clear();
        const int seq = setup_.opt(kOptSequence);
        if (seq == 0 || seq == 2)
            for (int k = most; k >= 1; --k) sizes_.push_back(k);
        if (seq == 0)
            for (int k = 2; k <= most; ++k) sizes_.push_back(k);
        if (seq == 1 || seq == 3)
            for (int k = 1; k <= most; ++k) sizes_.push_back(k);
        if (seq == 1)
            for (int k = most - 1; k >= 1; --k) sizes_.push_back(k);
    }

    void startHand() {
        const int n = seats();
        ++handIndex_;
        handSize_ = sizes_[static_cast<size_t>(handIndex_)];
        dealer_ = (dealer_ + 1) % n;
        std::vector<Card> deck = makeDeck();
        rng_.shuffle(deck);
        hands_.assign(static_cast<size_t>(n), {});
        size_t k = 0;
        for (int i = 0; i < handSize_; ++i)
            for (int s = 1; s <= n; ++s) hands_[static_cast<size_t>((dealer_ + s) % n)].push_back(deck[k++]);
        turnUp_ = kNoCard;
        trump_ = -1;
        if (k < deck.size()) {
            turnUp_ = deck[k++];
            trump_ = suitOf(turnUp_);
        }
        stock_.assign(deck.begin() + static_cast<long>(k), deck.end());
        bids_.assign(static_cast<size_t>(n), -1);
        taken_.assign(static_cast<size_t>(n), 0);
        trick_.clear();
        lastTrick_.clear();
        lastWinner_ = -1;
        played_ = 0;
        voids_.assign(static_cast<size_t>(n), 0);
        phase_ = kBidding;
        turn_ = (dealer_ + 1) % n;
        note("Hand " + std::to_string(handIndex_ + 1) + ": " + seatName(dealer_) + " deals " + std::to_string(handSize_) +
             (handSize_ == 1 ? " card. " : " cards. ") +
             (turnUp_ != kNoCard ? "The " + cardName(turnUp_) + " is turned up: " + suitWord(trump_) + " are trumps."
                                 : std::string("No trumps.")));
    }

    int chosenBid(const std::vector<Pick>& sel) const {
        for (const Pick& p : sel)
            if (p.kind == Pick::ButtonPick && p.zone == kBidMark) return std::clamp(p.index, 0, handSize_);
        return 0;
    }

    bool bidAllowed(int seat, int b) const {
        if (b < 0 || b > handSize_) return false;
        if (seat == dealer_ && hookOn()) {
            int sum = 0;
            for (int s = 0; s < seats(); ++s)
                if (s != seat) sum += std::max(0, bids_[static_cast<size_t>(s)]);
            if (sum + b == handSize_) return false;
        }
        return true;
    }

    std::vector<Card> legalPlays(int seat) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        if (trick_.empty()) return hand;
        const int led = suitOf(trick_[0].second);
        auto v = tricks::mayFollow(hand, led, rules());
        if (mustTrump() && trump_ >= 0 && !tricks::hasSuit(hand, led, rules()) && tricks::hasSuit(hand, trump_, rules())) {
            std::vector<Card> t;
            for (Card c : hand)
                if (suitOf(c) == trump_) t.push_back(c);
            return t;
        }
        return v;
    }

    int handScore(int bid, int won) const {
        const bool exact = bid == won;
        switch (setup_.opt(kOptScoring)) {
        case 1: return won + (exact ? 10 : 0);
        case 2: return exact ? 10 + bid * bid : -(bid - won) * (bid - won);
        default: return exact ? 10 + bid : 0;
        }
    }

    void endHand() {
        ++handsDone_;
        const int n = seats();
        std::ostringstream sum;
        sum << "End of hand " << handIndex_ + 1 << " (" << handSize_ << (handSize_ == 1 ? " card" : " cards") << ")\n\n";
        for (int s = 0; s < n; ++s) {
            const int b = bids_[static_cast<size_t>(s)], w = taken_[static_cast<size_t>(s)];
            const int g = handScore(b, w);
            lastGain_[static_cast<size_t>(s)] = g;
            scores_[static_cast<size_t>(s)] += g;
            sum << seatName(s) << ": bid " << b << ", won " << w << (b == w ? " - exact! " : " - missed ") << (g >= 0 ? "+" : "")
                << g << "   total " << scores_[static_cast<size_t>(s)] << "\n";
        }
        if (handIndex_ + 1 >= static_cast<int>(sizes_.size())) {
            phase_ = kOver;
            sum << "\n" << resultText();
            note(resultText());
            notePause(sum.str());
            return;
        }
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

    int heuristicBid(int seat, int level, tabletop::Rng& rng) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        int b;
        if (level <= 1) {
            b = 0;
            for (Card c : hand) b += rankOf(c) == kAce || (suitOf(c) == trump_ && rankOf(c) >= kQueen);
            b += rng.below(3) - 1;
        } else {
            b = (tricks::estimateTricks10(hand, trump_, seats()) + 4) / 10;
        }
        b = std::clamp(b, 0, handSize_);
        if (!bidAllowed(seat, b)) b = b > 0 && (level <= 1 || bidAllowed(seat, b - 1)) ? b - 1 : b + 1;
        if (!bidAllowed(seat, b)) b = b + 2 <= handSize_ ? b + 2 : 0;
        return std::clamp(b, 0, handSize_);
    }

    Card heuristicPlay(int seat, int level, tabletop::Rng& rng) const {
        tricks::PlayView v;
        v.hand = &hands_[static_cast<size_t>(seat)];
        v.legal = legalPlays(seat);
        v.trick = &trick_;
        v.rules = rules();
        v.seat = seat;
        v.partner = -1;
        v.inTrick = seats();
        Mask known = 0;
        if (turnUp_ != kNoCard) known |= tricks::bit(turnUp_);
        v.unseen = unseenBy(seat, ~tricks::Mask(0), known);
        const int want = taken_[static_cast<size_t>(seat)] < bids_[static_cast<size_t>(seat)] ? +1 : -1;
        return tricks::choosePlay(v, want, level, rng);
    }

    using Mask = tricks::Mask;
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<OhHell>(s); }

} // namespace

namespace tricks {
std::unique_ptr<Match> rigOhHell(const Setup& s, const Rig& r) { return std::make_unique<OhHell>(s, r); }
std::vector<int> ohHellScores(const Match& m) { return static_cast<const OhHell&>(m).scoreList(); }
} // namespace tricks

const GameInfo& ohHellInfo() {
    static const GameInfo info{
        "ohhell",
        "Oh Hell",
        "Trick-taking",
        "Bid exactly how many tricks you will take.",
        3,
        7,
        4,
        false,
        {
            {"sequence", "Hand sequence", "How the number of cards changes from hand to hand.",
             {"Down then up", "Up then down", "Down only", "Up only"}, 0},
            {"largest", "Largest hand", "Cards in the biggest hand.",
             {"10 (8 for six, 7 for seven)", "7", "As many as possible"}, 0},
            {"hook", "Dealer's restriction", "The last bid may not make the bids add up to the tricks.", {"On", "Off"}, 0},
            {"scoring", "Scoring", "What a hand scores.",
             {"Exact: 10 + bid", "1 per trick, +10 if exact", "Square: 10 + bid squared"}, 0},
            {"musttrump", "Must trump", "A player who can't follow suit must play a trump if they have one.",
             {"Off", "On"}, 0},
        },
        &create,
        17, // tutorialSeed: you bid or lead first, with a hand that shows the main moves
    };
    return info;
}

} // namespace ct
