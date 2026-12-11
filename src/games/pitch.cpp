// Pitch (docs/rules/pitch.md): auction Pitch, or Setback. Six cards each,
// one round of bidding for High, Low, Jack and Game; the high bidder leads
// ("pitches") a card and its suit is trumps. The 10-point game (off-jack,
// jokers and the trey) and the 9-point game (the five of trumps) are
// options, and so are partnerships with four players.
#include <algorithm>
#include <sstream>

#include "cards/table.hpp"
#include "families/classictricks/rig.hpp"
#include "families/tricks/trickmatch.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using tricks::Mask;
using tricks::Play;

enum Opt { kOptPoints, kOptPartners, kOptSmudge, kOptLength };
enum Variant { kFour = 0, kTen = 1, kNine = 2 };
enum ActType { kBid = 0, kPlay = 1 };
enum Phase { kBidding, kPlaying, kOver };
enum ButtonId { kBtnBid = 100 }; // + bid (0: pass)
constexpr int kSmudge = 5;

// The 10-point game: the jokers and the jack of the trump suit's colour
// (the off-jack) belong to trumps, ranking A K Q J, off-jack, jokers, 10..2.
int offJackSuit(int trump) {
    switch (trump) {
    case kClubs: return kSpades;
    case kSpades: return kClubs;
    case kHearts: return kDiamonds;
    case kDiamonds: return kHearts;
    default: return -1;
    }
}
int suitTen(Card c, int trump) {
    if (isJoker(c)) return trump;
    if (trump >= 0 && rankOf(c) == kJack && suitOf(c) == offJackSuit(trump)) return trump;
    return suitOf(c);
}
int powerTen(Card c, int trump) {
    if (isJoker(c)) return 11;
    if (trump < 0 || suitTen(c, trump) != trump) return rankOf(c);
    if (rankOf(c) == kJack) return suitOf(c) == trump ? 13 : 12;
    if (rankOf(c) > kJack) return rankOf(c) + 2; // Q 14, K 15, A 16
    return rankOf(c);
}

int gamePoints(Card c) {
    switch (rankOf(c)) {
    case 10: return 10;
    case kAce: return 4;
    case kKing: return 3;
    case kQueen: return 2;
    case kJack: return 1;
    default: return 0;
    }
}

struct Taken {
    int seat; // who played it
    Card card;
    int winner; // who won the trick
};

class Pitch : public tricks::TrickMatch {
public:
    explicit Pitch(const Setup& s) : TrickMatch(s) {
        init();
        dealer_ = rng_.below(seats());
        startHand();
    }

    // Tests: a deal set by hand.
    Pitch(const Setup& s, const classic::Rig& r) : TrickMatch(s) {
        init();
        dealer_ = (r.dealer + seats() - 1) % seats();
        for (size_t i = 0; i < r.scores.size() && i < scores_.size(); ++i) scores_[i] = r.scores[i];
        startHand();
        hands_ = r.hands;
        stock_.clear();
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Pitch>(*this); }
    const std::vector<int>& scoreList() const { return scores_; }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        if (phase_ == kOver) return {};
        return {turn_};
    }

    bool isLegal(const Action& a) const override {
        if (a.seat != turn_ || phase_ == kOver || a.args.size() != 1) return false;
        if (a.type == kBid) return phase_ == kBidding && bidAllowed(a.seat, a.args[0]);
        if (a.type == kPlay) return phase_ == kPlaying && hasCard(legalPlays(a.seat), a.args[0]);
        return false;
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (phase_ == kOver || seat != turn_) return v;
        if (phase_ == kBidding) {
            for (int b = 0; b <= maxBid(); ++b)
                if (bidAllowed(seat, b)) v.push_back({kBid, seat, {b}});
        } else {
            for (Card c : legalPlays(seat)) v.push_back({kPlay, seat, {c}});
        }
        return v;
    }

    std::vector<int> standings() const override {
        if (partners()) return teamStandings(leadingSide());
        std::vector<int> order(static_cast<size_t>(seats()));
        for (int s = 0; s < seats(); ++s) order[static_cast<size_t>(s)] = s;
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
            if ((a == winner_) != (b == winner_)) return a == winner_;
            return scores_[static_cast<size_t>(a)] > scores_[static_cast<size_t>(b)];
        });
        return order;
    }

    std::vector<int> winners() const override {
        if (partners()) {
            const int w = leadingSide();
            return {w, w + 2};
        }
        return {standings().front()};
    }

    std::string resultText() const override {
        // Only a bidder who makes the bid goes out: say so, as another may score as much.
        const std::string why = winner_ >= 0 ? ": made the bid to reach " + std::to_string(target()) : "";
        if (partners()) {
            const int w = leadingSide();
            return tricks::pairName(*this, w, w + 2) + " win " + std::to_string(scores_[static_cast<size_t>(w)]) + " to " +
                   std::to_string(scores_[static_cast<size_t>(1 - w)]) + why + "!";
        }
        const int w = standings().front();
        return seatName(w) + " wins with " + countOf(scores_[static_cast<size_t>(w)], "point") + why + "!";
    }

    std::vector<ResultLine> resultLines() const override {
        std::vector<std::pair<std::vector<int>, std::string>> rows;
        if (partners()) {
            const int w = leadingSide();
            for (int t : {w, 1 - w}) rows.push_back({{t, t + 2}, countOf(scores_[static_cast<size_t>(t)], "point")});
        } else {
            for (int s : standings()) rows.push_back({{s}, countOf(scores_[static_cast<size_t>(s)], "point")});
        }
        auto out = resultSides(rows);
        // The winner went out: first alone, whatever the others scored.
        for (size_t i = 1; i < out.size(); ++i)
            out[i].place = i > 1 && out[i].score == out[i - 1].score ? out[i - 1].place : static_cast<int>(i) + 1;
        return out;
    }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int v = std::max(0, viewer);
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Pitch. Each hand there are " + std::to_string(handPoints()) +
                         " points to win: " + pointsText() + " The first " + std::string(partners() ? "side" : "player") +
                         " to reach " + std::to_string(target()) + " points by making their own bid wins.",
                     kPointNothing});
        t.push_back({"These are your " + std::to_string(hands_[static_cast<size_t>(v)].size()) +
                         " cards. Before play, everyone bids once, starting on the dealer's left: how many of the "
                         "points you think you can win if you choose trumps.",
                     kZoneHand});
        if (partners())
            t.push_back({"This is your partner, " + seatName((v + 2) % 4) + ". Your points are added together.",
                         kZoneOpponent + (v + 2) % 4});
        else
            t.push_back({"The other players. Everyone plays for themselves.", kZoneOpponent + (v + 1) % seats()});
        t.push_back({"The highest bidder 'pitches': leads the first card, and its suit becomes trumps. Then each "
                     "player plays one card to the trick. If you can follow the suit led you must, but you may "
                     "always play a trump instead. The highest trump wins, or the highest card of the suit led.",
                     kPointNothing});
        t.push_back({"The bidder must win at least the points they bid, or that many points are taken off their "
                     "score (they are 'set back'). Everyone else keeps whatever points they win.",
                     kPointNothing});
        t.push_back({"The bids and scores are on the name plates.", kPointTags});
        t.push_back({"Trumps, the high bid and the scores are here.", kPointSidebar});
        t.push_back({"Every bid and card is written here.", kPointLog});
        t.push_back({"This line says what to do now. To bid, press a button above your cards; to play, click a card.",
                     kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        if (seat != turn_) return "Waiting for " + seatName(turn_) + ".";
        if (phase_ == kBidding) {
            std::string t = "Bid how many points you think you can win with your best suit as trumps, or pass. ";
            if (highBid_ > 0) t += seatName(highBidder_) + " has bid " + bidName(highBid_) + ": you must bid more. ";
            if (seat == dealer_ && stealOn() && highBid_ > 0) t += "As dealer you may also take the bid at the same number. ";
            if (seat == dealer_ && highBid_ == 0)
                t += "Everyone else passed, so as dealer you must bid at least " + std::to_string(minBid()) + ". ";
            return t + "Count: the Ace of a suit wins High; the 2 (or a low card) may win Low; the Jack is a point if "
                       "you can win the trick it falls in; tens and court cards count towards Game.";
        }
        if (trump_ < 0)
            return "You won the bid, so you pitch: lead any card, and its suit becomes trumps. Leading your highest "
                   "trump draws out the others' trumps and wins High.";
        std::string t;
        if (side(seat) == side(highBidder_))
            t = "You " + std::string(seat == highBidder_ ? "" : "and your partner ") + "need " +
                std::to_string(highBid_) + " points to make the bid. ";
        else
            t = "Stop " + seatName(highBidder_) + " making " + bidName(highBid_) + ", and win points of your own. ";
        t += "Win tricks with the Jack" + std::string(variant() == kTen ? ", the off-jack, the jokers, the 3" : "") +
             std::string(variant() == kNine ? ", the 5" : "") + " and tens in them. ";
        const auto r = rules();
        const int led = trick_.empty() ? -1 : r.suit(trick_[0].second);
        if (led >= 0 && led != trump_ && tricks::hasSuit(hands_[static_cast<size_t>(seat)], led, r)) {
            // Pitch's own rule: following a plain suit, a trump is always allowed.
            const Play win = trick_[static_cast<size_t>(tricks::winningIndex(trick_, r))];
            return t + seatName(trick_[0].first) + " led the " + cardName(trick_[0].second) + ". You have " +
                   suitWord(led) + ", so you must play one of them or a trump (" + suitWord(trump_) +
                   "): in Pitch you may always trump. The " + cardName(win.second) + " (" + seatName(win.first) +
                   ") is winning so far. Rule of thumb: trump a trick worth having, and throw a low card of no "
                   "value into one you can't win.";
        }
        return t + playHelp(seat, legalPlays(seat), r, partners() ? (seat + 2) % 4 : -1, +1);
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        if (phase_ == kBidding) {
            const int b = heuristicBid(seat, level, rng);
            if (level >= 3) {
                std::vector<Action> cands;
                for (int x : {0, b - 1, b, b + 1})
                    if (bidAllowed(seat, x) && (cands.empty() || cands.back().args[0] != x)) cands.push_back({kBid, seat, {x}});
                if (!cands.empty()) return searchBest(seat, cands, 10, rng);
            }
            return {kBid, seat, {b}};
        }
        if (phase_ != kPlaying) return {};
        const auto legal = legalPlays(seat);
        if (level >= 3 && legal.size() > 1) {
            std::vector<Action> cands;
            for (Card c : legal) cands.push_back({kPlay, seat, {c}});
            return searchBest(seat, cands, std::max(6, 48 / static_cast<int>(legal.size())), rng);
        }
        return {kPlay, seat, {heuristicPlay(seat, level, rng)}};
    }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        (void)sel;
        Scene sc;
        const int n = seats();
        const bool seated = viewer >= 0 && viewer < n;
        std::vector<int> counts(static_cast<size_t>(n));
        std::vector<std::string> line2(static_cast<size_t>(n));
        for (int s = 0; s < n; ++s) {
            counts[static_cast<size_t>(s)] = static_cast<int>(hands_[static_cast<size_t>(s)].size());
            std::string l = partners() ? std::string(s % 2 == 0 ? "Side A " : "Side B ") + std::to_string(scores_[static_cast<size_t>(side(s))])
                                       : "Score " + std::to_string(scores_[static_cast<size_t>(s)]);
            const int b = bids_[static_cast<size_t>(s)];
            if (b == 0) l += "  passed";
            else if (b > 0) l += "  bid " + bidName(b);
            if (s == dealer_) l += "  (dealer)";
            line2[static_cast<size_t>(s)] = l;
        }
        addTable(sc, viewer, n, counts, line2, waitingOn());
        spreadTopRow(sc);
        auto centre = n >= 6 ? &tricks::addCentreRow : &addCentre;
        if (!trick_.empty()) centre(sc, viewer, n, trick_, -1);
        else if (!lastTrick_.empty()) centre(sc, viewer, n, lastTrick_, lastWinner_);
        const bool myTurn = seated && viewer == turn_ && phase_ != kOver;
        if (seated) {
            const auto shown = shownHand(viewer);
            std::function<bool(Card)> playable;
            if (phase_ == kPlaying && myTurn) {
                const auto legal = legalPlays(viewer);
                playable = [legal](Card c) { return hasCard(legal, c); };
            }
            sc.zones.push_back(handZone(shown, playable, {}));
        }
        if (phase_ == kOver) {
            sc.prompt = resultText();
        } else if (phase_ == kBidding) {
            if (myTurn) {
                // As bidAllowed(): the dealer may take the bid at the same number.
                const bool top = highBid_ >= maxBid();
                if (highBid_ == 0)
                    sc.prompt = viewer == dealer_ ? "Everyone passed: you must bid." : "Your bid, or pass.";
                else if (viewer == dealer_ && stealOn())
                    sc.prompt = "You are the dealer: take the bid at " + bidName(highBid_) +
                                (top ? ", or pass." : ", bid higher, or pass.");
                else
                    sc.prompt = top ? bidName(highBid_) + " is the top bid: you can only pass."
                                    : "Your bid: more than " + bidName(highBid_) + ", or pass.";
                for (int b = 0; b <= maxBid(); ++b)
                    if (bidAllowed(viewer, b))
                        sc.buttons.push_back({kBtnBid + b, b == 0                         ? "Pass"
                                                           : smudgeOn() && b == kSmudge ? "Smudge (all 6 tricks)"
                                                                                        : bidName(b)});
            } else {
                sc.prompt = "Waiting for " + seatName(turn_) + " to bid.";
            }
        } else if (myTurn) {
            sc.prompt = trump_ < 0 ? "You pitch: lead a card to set trumps." : trick_.empty() ? "Your lead." : "Your turn: follow suit or trump.";
        } else {
            sc.prompt = "Waiting for " + seatName(turn_) + ".";
        }

        static const char* names[] = {"4-point Pitch", "10-point Pitch", "9-point Pitch"};
        sc.sidebar.push_back(std::string(names[variant()]) + ", game to " + std::to_string(target()));
        sc.sidebar.push_back("Hand " + std::to_string(handNo_) + "   dealer " + seatName(dealer_));
        if (highBid_ > 0) sc.sidebar.push_back("High bid: " + seatName(highBidder_) + ", " + bidName(highBid_));
        sc.sidebar.push_back("Trumps: " + std::string(trump_ >= 0 ? suitName(trump_) : "not set yet"));
        sc.sidebar.push_back("");
        if (partners()) {
            for (int t = 0; t < 2; ++t)
                sc.sidebar.push_back(std::string(t == 0 ? "Side A: " : "Side B: ") + tricks::pairName(*this, t, t + 2) + "  " +
                                     std::to_string(scores_[static_cast<size_t>(t)]));
        } else {
            for (int s : standings()) sc.sidebar.push_back(seatName(s) + ": " + std::to_string(scores_[static_cast<size_t>(s)]));
        }
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer < 0 || viewer >= seats() || viewer != turn_ || phase_ == kOver) return r;
        Action a;
        if (phase_ == kPlaying && p.kind == Pick::CardPick && p.zone == kZoneHand) {
            const auto shown = shownHand(viewer);
            if (p.index < 0 || p.index >= static_cast<int>(shown.size())) return r;
            a = {kPlay, viewer, {shown[static_cast<size_t>(p.index)]}};
        } else if (phase_ == kBidding && p.kind == Pick::ButtonPick && p.button >= kBtnBid) {
            a = {kBid, viewer, {p.button - kBtnBid}};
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
            const int b = a.args[0];
            bids_[static_cast<size_t>(a.seat)] = b;
            if (b == 0) {
                note(seatName(a.seat) + " passes.");
            } else {
                note(seatName(a.seat) + " bids " + bidName(b) +
                     (b == highBid_ ? " (the dealer takes the bid)."
                      : smudgeOn() && b == kSmudge ? " (all six tricks and all four points)."
                                                   : "."));
                highBid_ = b;
                highBidder_ = a.seat;
            }
            if (a.seat == dealer_) {
                phase_ = kPlaying;
                turn_ = highBidder_;
                note(seatName(highBidder_) + " wins the bid with " + bidName(highBid_) + " and pitches.");
            } else {
                turn_ = (turn_ + 1) % n;
            }
            return;
        }
        const Card c = a.args[0];
        removeCards(hands_[static_cast<size_t>(a.seat)], {c});
        if (trump_ < 0) {
            trump_ = suitOf(c);
            note(seatName(a.seat) + " pitches the " + cardName(c) + ": " + suitWord(trump_) + " are trumps.");
        } else {
            note(seatName(a.seat) + " plays the " + cardName(c) + ".");
        }
        // A trump proves no void: in Pitch you may trump while holding the suit led.
        if (rules().suit(c) != trump_) noteFollow(a.seat, c, rules());
        trick_.push_back({a.seat, c});
        if (static_cast<int>(trick_.size()) < n) {
            turn_ = (turn_ + 1) % n;
            return;
        }
        const int w = tricks::winner(trick_, rules());
        ++gameTricks_[static_cast<size_t>(w)];
        ++tricksWon_[static_cast<size_t>(side(w))];
        note(seatName(w) + " wins the trick.");
        for (const Play& p : trick_) {
            played_ |= tricks::bit(p.second);
            taken_.push_back({p.first, p.second, w});
        }
        lastTrick_ = trick_;
        lastWinner_ = w;
        trick_.clear();
        turn_ = w;
        if (hands_[static_cast<size_t>(w)].empty()) endHand();
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // Other hands and the undealt cards are unknown.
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
        const int me = side(seat);
        for (int t = 0; t < sides(); ++t) (t == me ? mine : others) += lastGain_[static_cast<size_t>(t)];
        long long v = mine * (sides() - 1) - others;
        if (winner_ >= 0) v += side(winner_) == me ? 1000 : -1000;
        return v;
    }

private:
    std::vector<int> scores_, lastGain_, bids_, tricksWon_;
    std::vector<Card> stock_;
    std::vector<Taken> taken_;
    Phase phase_ = kBidding;
    int dealer_ = 0, handNo_ = 0, trump_ = -1, highBid_ = 0, highBidder_ = -1, winner_ = -1;

    int variant() const { return std::clamp(setup_.opt(kOptPoints), 0, 2); }
    bool partners() const { return setup_.opt(kOptPartners) == 1 && seats() == 4; }
    bool smudgeOn() const { return variant() == kFour && setup_.opt(kOptSmudge) == 0; }
    bool stealOn() const { return variant() != kTen; }
    int sides() const { return partners() ? 2 : seats(); }
    int side(int s) const { return partners() ? s % 2 : s; }
    int minBid() const { return 2; }
    int maxBid() const { return variant() == kTen ? 10 : variant() == kNine ? 9 : smudgeOn() ? kSmudge : 4; }
    int handPoints() const { return variant() == kTen ? 10 : variant() == kNine ? 9 : 4; }
    int target() const {
        const bool shortGame = setup_.opt(kOptLength) == 1;
        switch (variant()) {
        case kTen: return shortGame ? 26 : 52;
        case kNine: return shortGame ? 11 : 21;
        default: return partners() ? (shortGame ? 11 : 21) : (shortGame ? 7 : 11);
        }
    }
    tricks::TrickRules rules() const {
        tricks::TrickRules r{trump_};
        if (variant() == kTen) r.suitFn = &suitTen, r.powerFn = &powerTen;
        return r;
    }
    std::string bidName(int b) const { return smudgeOn() && b == kSmudge ? "Smudge" : std::to_string(b); }

    std::string pointsText() const {
        switch (variant()) {
        case kTen:
            return "High (holding the top trump), Low (holding the lowest trump), and winning in tricks the Jack, "
                   "the off-jack (the other Jack of the same colour), each Joker, the 3 of trumps (3 points) and "
                   "Game (the most card points: tens 10, Aces 4, Kings 3, Queens 2, Jacks 1).";
        case kNine:
            return "High (holding the top trump), Low (winning the lowest trump), Jack (winning the Jack of trumps), "
                   "the 5 of trumps (5 points to whoever wins it) and Game (the most card points: tens 10, Aces "
                   "4, Kings 3, Queens 2, Jacks 1).";
        default:
            return "High (holding the top trump), Low (winning the lowest trump in a trick), Jack (winning the "
                   "Jack of trumps) and Game (the most card points in your tricks: tens 10, Aces 4, Kings 3, "
                   "Queens 2, Jacks 1).";
        }
    }

    void init() {
        scores_.assign(static_cast<size_t>(sides()), 0);
        lastGain_.assign(static_cast<size_t>(sides()), 0);
    }

    int cardsEach() const { return variant() == kTen ? std::min(9, 54 / seats()) : 6; }

    void startHand() {
        const int n = seats();
        ++handNo_;
        dealer_ = (dealer_ + 1) % n;
        std::vector<Card> deck = makeDeck(1, variant() == kTen ? 2 : 0);
        rng_.shuffle(deck);
        hands_.assign(static_cast<size_t>(n), {});
        size_t k = 0;
        // Dealt in two rounds of three (or all at once for a 10-point deal).
        const int each = cardsEach();
        const int packet = each % 3 == 0 ? 3 : 1;
        for (int round = 0; round < each / packet; ++round)
            for (int j = 1; j <= n; ++j)
                for (int i = 0; i < packet; ++i) hands_[static_cast<size_t>((dealer_ + j) % n)].push_back(deck[k++]);
        stock_.assign(deck.begin() + static_cast<long>(k), deck.end());
        bids_.assign(static_cast<size_t>(n), -1);
        tricksWon_.assign(static_cast<size_t>(sides()), 0);
        taken_.clear();
        trick_.clear();
        lastTrick_.clear();
        lastWinner_ = -1;
        played_ = 0;
        voids_.assign(static_cast<size_t>(n), 0);
        trump_ = -1;
        highBid_ = 0;
        highBidder_ = -1;
        phase_ = kBidding;
        turn_ = (dealer_ + 1) % n;
        note("Hand " + std::to_string(handNo_) + ": " + seatName(dealer_) + " deals " + std::to_string(each) + " cards each.");
    }

    std::vector<Card> shownHand(int seat) const {
        auto h = sortedHand(hands_[static_cast<size_t>(seat)]);
        return h;
    }

    bool bidAllowed(int seat, int b) const {
        if (b == 0) return !(seat == dealer_ && highBid_ == 0);
        if (b < minBid() || b > maxBid()) return false;
        if (b > highBid_) return true;
        return seat == dealer_ && stealOn() && b == highBid_ && highBid_ > 0;
    }

    std::vector<Card> legalPlays(int seat) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        if (trick_.empty()) {
            if (trump_ >= 0) return hand;
            std::vector<Card> v; // the pitch: a joker can't set trumps
            for (Card c : hand)
                if (!isJoker(c)) v.push_back(c);
            return v.empty() ? hand : v;
        }
        const auto r = rules();
        const int led = r.suit(trick_[0].second);
        if (!tricks::hasSuit(hand, led, r)) return hand;
        std::vector<Card> v;
        for (Card c : hand)
            if (r.suit(c) == led || r.suit(c) == trump_) v.push_back(c);
        return v;
    }

    // ---- Scoring --------------------------------------------------------------

    void endHand() {
        ++handsDone_;
        const auto r = rules();
        const int n = sides();
        std::vector<int> pts(static_cast<size_t>(n), 0);
        std::ostringstream sum;
        sum << "End of hand " << handNo_ << ": " << suitWord(trump_) << " were trumps\n\n";
        auto who = [&](int s) { return partners() ? tricks::pairName(*this, s % 2, s % 2 + 2) : seatName(s); };
        auto award = [&](const std::string& what, int seat, int value) {
            pts[static_cast<size_t>(side(seat))] += value;
            sum << what << ": " << who(seat) << (value > 1 ? " (" + std::to_string(value) + ")" : "") << "\n";
            note(what + ": " + who(seat) + (value > 1 ? " (" + std::to_string(value) + " points)." : "."));
        };
        // High and Low.
        const Taken* high = nullptr;
        const Taken* low = nullptr;
        for (const Taken& t : taken_) {
            if (r.suit(t.card) != trump_) continue;
            if (!high || r.power(t.card) > r.power(high->card)) high = &t;
            if (!isJoker(t.card) && !(variant() == kTen && rankOf(t.card) == kJack && suitOf(t.card) != trump_) &&
                (!low || r.power(t.card) < r.power(low->card)))
                low = &t;
        }
        if (high) award("High (the " + cardName(high->card) + ")", high->seat, 1);
        if (low) award("Low (the " + cardName(low->card) + ")", variant() == kTen ? low->seat : low->winner, 1);
        int jokers = 0;
        for (const Taken& t : taken_) {
            if (t.card == makeCard(trump_, kJack)) award("Jack", t.winner, 1);
            if (variant() == kTen && t.card == makeCard(offJackSuit(trump_), kJack)) award("Off-jack", t.winner, 1);
            if (variant() == kTen && isJoker(t.card)) award(++jokers == 1 ? "First joker" : "Second joker", t.winner, 1);
            if (variant() == kTen && t.card == makeCard(trump_, 3)) award("The 3 of trumps", t.winner, 3);
            if (variant() == kNine && t.card == makeCard(trump_, 5)) award("The 5 of trumps", t.winner, 5);
        }
        // Game.
        std::vector<int> game(static_cast<size_t>(n), 0);
        for (const Taken& t : taken_) game[static_cast<size_t>(side(t.winner))] += isJoker(t.card) ? 0 : gamePoints(t.card);
        const int best = *std::max_element(game.begin(), game.end());
        if (std::count(game.begin(), game.end(), best) == 1) {
            const int g = static_cast<int>(std::max_element(game.begin(), game.end()) - game.begin());
            award("Game (" + countOf(best, "card point") + ")", g, 1);
        } else {
            sum << "Game: tied at " << best << ", nobody scores it\n";
            note("Game is tied: nobody scores it.");
        }
        sum << "\n";
        // The bidder's side must make its bid.
        const int bs = side(highBidder_);
        const int made = pts[static_cast<size_t>(bs)];
        bool ok = made >= highBid_;
        if (smudgeOn() && highBid_ == kSmudge) ok = made == 4 && tricksWon_[static_cast<size_t>(bs)] == cardsEach();
        const std::string bidder = who(highBidder_);
        for (int t = 0; t < n; ++t) {
            int g = pts[static_cast<size_t>(t)];
            if (t == bs) g = ok ? (highBid_ == kSmudge && smudgeOn() ? kSmudge : made) : -highBid_;
            lastGain_[static_cast<size_t>(t)] = g;
            scores_[static_cast<size_t>(t)] += g;
        }
        if (ok) {
            sum << bidder << " bid " << bidName(highBid_) << " and made it: +" << lastGain_[static_cast<size_t>(bs)] << "\n";
            note(bidder + " made the bid of " + bidName(highBid_) + ".");
        } else {
            sum << bidder << " bid " << bidName(highBid_) << " and won " << made << ": set back " << highBid_ << "\n";
            note(bidder + " won " + std::to_string(made) + " and is set back " + std::to_string(highBid_) + ".");
        }
        sum << "\n";
        for (int t = 0; t < n; ++t) {
            const int g = lastGain_[static_cast<size_t>(t)];
            sum << (partners() ? tricks::pairName(*this, t, t + 2) : seatName(t)) << ":  " << (g >= 0 ? "+" : "") << g
                << "   total " << scores_[static_cast<size_t>(t)] << "\n";
        }
        // Only a bidder who makes the bid can go out.
        if (ok && scores_[static_cast<size_t>(bs)] >= target()) {
            winner_ = highBidder_;
            phase_ = kOver;
            sum << "\n" << resultText();
            note(resultText());
            notePause(sum.str());
            return;
        }
        notePause(sum.str());
        startHand();
    }

    int leadingSide() const {
        if (winner_ >= 0) return side(winner_);
        return scores_[1] > scores_[0] ? 1 : 0;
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

    // Expected points, in tenths, with `suit` as trumps.
    int estimate(const std::vector<Card>& hand, int suit) const {
        tricks::TrickRules r{suit};
        if (variant() == kTen) r.suitFn = &suitTen, r.powerFn = &powerTen;
        std::vector<int> powers;
        int gamePts = 0;
        for (Card c : hand) {
            if (r.suit(c) == suit) powers.push_back(r.power(c));
            gamePts += isJoker(c) ? 0 : gamePoints(c);
        }
        const int trumps = static_cast<int>(powers.size());
        if (trumps == 0) return 0;
        const int top = *std::max_element(powers.begin(), powers.end());
        const int bottom = *std::min_element(powers.begin(), powers.end());
        const int topPower = variant() == kTen ? 16 : kAce;
        int v = 0;
        v += top == topPower ? 10 : top == topPower - 1 ? 6 : top == topPower - 2 ? 3 : 0; // High
        v += bottom <= 2 ? 8 : bottom == 3 ? 5 : bottom == 4 ? 3 : 0;                    // Low
        auto has = [&](Card c) { return hasCard(hand, c); };
        if (has(makeCard(suit, kJack))) v += trumps >= 3 ? 8 : 5;
        if (variant() == kTen) {
            if (has(makeCard(offJackSuit(suit), kJack))) v += trumps >= 3 ? 6 : 4;
            v += static_cast<int>(std::count(hand.begin(), hand.end(), kJoker)) * 5;
            if (has(makeCard(suit, 3))) v += trumps >= 4 ? 18 : 10;
        }
        if (variant() == kNine && has(makeCard(suit, 5))) v += trumps >= 3 ? 35 : 20;
        v += std::min(8, gamePts / 3) + (trumps >= 3 ? 2 : 0); // Game
        v += (trumps - 2) * 3;
        return v;
    }

    int bestSuit(const std::vector<Card>& hand, int* value = nullptr) const {
        int best = 0, bestV = -1;
        for (int s = 0; s < 4; ++s) {
            const int v = estimate(hand, s);
            if (v > bestV) best = s, bestV = v;
        }
        if (value) *value = bestV;
        return best;
    }

    int heuristicBid(int seat, int level, tabletop::Rng& rng) const {
        int est = 0;
        bestSuit(hands_[static_cast<size_t>(seat)], &est);
        int b = level <= 1 ? (est + rng.below(10)) / 10 : (est + 2) / 10;
        if (partners() && highBidder_ >= 0 && side(highBidder_) == side(seat) && level >= 2) b = std::min(b, highBid_); // don't overcall partner
        b = std::min(b, smudgeOn() ? 4 : maxBid()); // a computer player never bids Smudge
        for (int x = b; x >= minBid(); --x)
            if (bidAllowed(seat, x)) return x;
        if (bidAllowed(seat, 0)) return 0;
        for (int x = minBid(); x <= maxBid(); ++x)
            if (bidAllowed(seat, x)) return x;
        return 0;
    }

    // Points a card is worth when it is captured (Game counts a little).
    int worth(Card c) const {
        const auto r = rules();
        int v = isJoker(c) ? 0 : gamePoints(c);
        if (trump_ >= 0 && r.suit(c) == trump_) {
            if (c == makeCard(trump_, kJack)) v += 30;
            if (variant() == kTen && (isJoker(c) || c == makeCard(offJackSuit(trump_), kJack))) v += 30;
            if (variant() == kTen && c == makeCard(trump_, 3)) v += 80;
            if (variant() == kNine && c == makeCard(trump_, 5)) v += 130;
            if (variant() != kTen && rankOf(c) <= 3) v += 15; // may be Low
        }
        return v;
    }

    Card heuristicPlay(int seat, int level, tabletop::Rng& rng) const {
        const auto legal = legalPlays(seat);
        if (legal.size() == 1) return legal[0];
        const auto& hand = hands_[static_cast<size_t>(seat)];
        const auto r = rules();
        auto strength = [&](Card c) { return tricks::strength(c, r); };
        auto lowest = [&](const std::vector<Card>& v) {
            return *std::min_element(v.begin(), v.end(), [&](Card a, Card b) { return strength(a) < strength(b); });
        };
        auto highest = [&](const std::vector<Card>& v) {
            return *std::max_element(v.begin(), v.end(), [&](Card a, Card b) { return strength(a) < strength(b); });
        };
        if (level <= 1 && rng.below(10) < 4) return legal[static_cast<size_t>(rng.below(static_cast<int>(legal.size())))];
        if (trump_ < 0) {
            // The pitch: the top card of the best suit.
            const int s = bestSuit(hand);
            std::vector<Card> inSuit;
            for (Card c : legal)
                if (suitOf(c) == s) inSuit.push_back(c);
            if (inSuit.empty()) return highest(legal);
            return *std::max_element(inSuit.begin(), inSuit.end(), [](Card a, Card b) { return rankOf(a) < rankOf(b); });
        }
        const Mask unseen = unseenBy(seat, ~Mask(0));
        const bool myBid = side(seat) == side(highBidder_);
        if (trick_.empty()) {
            // Draw trumps with a sure winner, else lead a low card of no worth.
            std::vector<Card> trumps, plain;
            for (Card c : legal) (r.suit(c) == trump_ ? trumps : plain).push_back(c);
            for (Card c : trumps)
                if (tricks::isMaster(c, unseen, r) && (myBid || level >= 2) && worth(c) < 30) return c;
            const auto& pool = plain.empty() ? legal : plain;
            return *std::min_element(pool.begin(), pool.end(),
                                     [&](Card a, Card b) { return worth(a) * 20 + strength(a) < worth(b) * 20 + strength(b); });
        }
        const bool last = static_cast<int>(trick_.size()) == seats() - 1;
        const Play cur = trick_[static_cast<size_t>(tricks::winningIndex(trick_, r))];
        const bool partnerWins = partners() && side(cur.first) == side(seat) &&
                                 (last || tricks::isMaster(cur.second, unseen, r));
        int trickWorth = 0;
        for (const Play& p : trick_) trickWorth += worth(p.second);
        std::vector<Card> winners, losers;
        for (Card c : legal) (tricks::wouldWin(trick_, seat, c, r) ? winners : losers).push_back(c);
        if (partnerWins) // give points to the partner
            return *std::max_element(legal.begin(), legal.end(), [&](Card a, Card b) {
                return worth(a) * 20 - strength(a) < worth(b) * 20 - strength(b);
            });
        if (!winners.empty()) {
            std::vector<Card> sure;
            for (Card c : winners)
                if (last || tricks::isMaster(c, unseen, r)) sure.push_back(c);
            if (!sure.empty()) {
                // A sure win: put our own point cards in it.
                const Card best = *std::max_element(sure.begin(), sure.end(), [&](Card a, Card b) {
                    return worth(a) * 20 - strength(a) < worth(b) * 20 - strength(b);
                });
                if (worth(best) > 0 || trickWorth > 0) return best;
                return lowest(sure);
            }
            if (trickWorth > 0) {
                // Worth a try with something that isn't itself valuable.
                std::vector<Card> cheap;
                for (Card c : winners)
                    if (worth(c) < 30) cheap.push_back(c);
                if (!cheap.empty()) return highest(cheap);
            }
        }
        const auto& pool = losers.empty() ? legal : losers;
        return *std::min_element(pool.begin(), pool.end(),
                                 [&](Card a, Card b) { return worth(a) * 20 + strength(a) < worth(b) * 20 + strength(b); });
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Pitch>(s); }

} // namespace

namespace classic {
std::unique_ptr<Match> rigPitch(const Setup& s, const Rig& r) { return std::make_unique<Pitch>(s, r); }
std::vector<int> pitchScores(const Match& m) { return static_cast<const Pitch&>(m).scoreList(); }
} // namespace classic

const GameInfo& pitchInfo() {
    static const GameInfo info{
        "pitch",
        "Pitch",
        "Trick-taking",
        "Bid for High, Low, Jack and Game.",
        2,
        7,
        4,
        false,
        {
            {"points", "Game", "Which points are played for.",
             {"4 points (Setback)", "10 points (jokers, off-jack, trey)", "9 points (the five of trumps)"}, 0},
            {"partners", "Partners", "With four players, play in two partnerships (partners sit opposite).",
             {"No, each for themselves", "Yes, with four players"}, 0},
            {"smudge", "Smudge", "4-point game: a bid of Smudge (5) wins all six tricks and all four points.",
             {"On", "Off"}, 0},
            {"length", "Game length", "The score a bidder must reach: standard, or shorter.", {"Standard", "Short"}, 0},
        },
        &create,
        13, // tutorialSeed: you bid first, with two Aces: a safe bid of 2 to make
    };
    return info;
}

} // namespace ct
