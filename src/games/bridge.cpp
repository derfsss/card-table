// Contract Bridge (docs/rules/bridge.md): the auction, the dummy, and
// rubber scoring (Chicago as an option). The declarer plays the dummy's
// cards: waitingOn() gives the declarer's seat on the dummy's turn.
#include <algorithm>
#include <sstream>

#include "cards/table.hpp"
#include "families/partners/partners.hpp"
#include "families/tricks/trickmatch.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using tricks::Play;

enum Opt { kOptScoring, kOptLength, kOptHonours };
enum ActType { kCall = 0, kPlay = 1 };
enum Phase { kBidding, kPlaying, kOver };
enum ButtonId { kBtnPass = 1, kBtnDouble = 2, kBtnRedouble = 3, kBtnDown = 4, kBtnUp = 5, kBtnStrain = 10 };
constexpr int kZoneDummy = 1;
constexpr int kLevelMark = -9; // the chosen bid level, kept in the selection
constexpr int kNT = 4;
// Calls: {0, 0} pass, {0, 1} double, {0, 2} redouble, {level 1..7, strain 0..4} a bid.
constexpr int kCallPass = 0, kCallDouble = 1, kCallRedouble = 2;

const char* strainName(int st, bool plural) {
    static const char* one[5] = {"Club", "Diamond", "Heart", "Spade", "No Trump"};
    static const char* many[5] = {"Clubs", "Diamonds", "Hearts", "Spades", "No Trumps"};
    return plural ? many[st] : one[st];
}
std::string bidName(int level, int st) {
    return std::to_string(level) + " " + strainName(st, level > 1);
}
std::string shortBid(int level, int st) {
    static const char* s[5] = {"C", "D", "H", "S", "NT"};
    return std::to_string(level) + s[st];
}
int rankOfBid(int level, int st) { return (level - 1) * 5 + st; }
tricks::TrickRules rulesFor(int strain) { return tricks::TrickRules{strain == kNT ? -1 : strain}; }

int hcpOf(const std::vector<Card>& hand) {
    int h = 0;
    for (Card c : hand) h += std::max(0, rankOf(c) - 10);
    return h;
}

struct Shape {
    int len[4] = {0, 0, 0, 0};
    int hcp = 0;
    bool balanced = false;
};
Shape shapeOf(const std::vector<Card>& hand) {
    Shape s;
    for (Card c : hand) ++s.len[suitOf(c) & 3];
    s.hcp = hcpOf(hand);
    int doubletons = 0, shorter = 0;
    for (int l : s.len) {
        doubletons += l == 2;
        shorter += l < 2;
    }
    s.balanced = shorter == 0 && doubletons <= 1;
    return s;
}

class Bridge : public tricks::TrickMatch {
public:
    explicit Bridge(const Setup& s) : TrickMatch(s) {
        dealer_ = rng_.below(4);
        startDeal(false);
    }

    Bridge(const Setup& s, const tricks::Rig& r) : TrickMatch(s) {
        dealer_ = (r.dealer + 3) % 4;
        if (r.scores.size() >= 6) {
            for (int t = 0; t < 2; ++t) {
                below_[t] = belowAll_[t] = r.scores[static_cast<size_t>(t)];
                above_[t] = r.scores[static_cast<size_t>(2 + t)];
                games_[t] = r.scores[static_cast<size_t>(4 + t)];
            }
        }
        startDeal(false);
        hands_ = r.hands;
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Bridge>(*this); }
    std::vector<int> scoreList() const {
        return {belowAll_[0], belowAll_[1], above_[0], above_[1], games_[0], games_[1]};
    }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        if (phase_ == kOver) return {};
        return {controller(turn_)};
    }

    bool isLegal(const Action& a) const override {
        if (phase_ == kOver || a.seat < 0 || a.seat > 3 || a.seat != controller(turn_)) return false;
        if (a.type == kCall) return phase_ == kBidding && a.args.size() == 2 && callLegal(a.seat, a.args[0], a.args[1]);
        if (a.type == kPlay) return phase_ == kPlaying && a.args.size() == 1 && hasCard(legalPlays(), a.args[0]);
        return false;
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (phase_ == kOver || seat != controller(turn_)) return v;
        if (phase_ == kBidding) {
            for (int k = 0; k < 3; ++k)
                if (callLegal(seat, 0, k)) v.push_back({kCall, seat, {0, k}});
            for (int l = 1; l <= 7; ++l)
                for (int st = 0; st < 5; ++st)
                    if (callLegal(seat, l, st)) v.push_back({kCall, seat, {l, st}});
        } else {
            for (Card c : legalPlays()) v.push_back({kPlay, seat, {c}});
        }
        return v;
    }

    std::vector<int> standings() const override { return teamStandings(winningSide()); }
    std::vector<int> winners() const override {
        const int w = winningSide();
        return {w, w + 2};
    }
    std::string resultText() const override {
        const int w = winningSide();
        if (total(0) == total(1)) return "A draw at " + std::to_string(total(0)) + " points each.";
        return tricks::pairName(*this, w, w + 2) + " win " + std::to_string(total(w)) + " to " +
               std::to_string(total(1 - w)) + "!";
    }

    std::vector<ResultLine> resultLines() const override {
        const int w = winningSide();
        return resultSides({{{w, w + 2}, countOf(total(w), "point")}, {{1 - w, 3 - w}, countOf(total(1 - w), "point")}});
    }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int v = std::max(0, viewer), partner = (v + 2) % 4;
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Contract Bridge. You and " + seatName(partner) + " (opposite you) play against " +
                         tricks::pairName(*this, (v + 1) % 4, (v + 3) % 4) +
                         ". Each deal has two parts: an auction, where the sides bid for the contract, then the play "
                         "of 13 tricks. " +
                         (chicago() ? "A round is four deals (Chicago scoring); the side with more points wins."
                                    : "Two games win a rubber; the side with more points at the end wins."),
                     kPointNothing});
        t.push_back({"These are your 13 cards. Count your high card points: Ace 4, King 3, Queen 2, Jack 1. "
                     "About 12 points are enough to open the bidding; your side needs about 25 between you for a "
                     "game.",
                     kZoneHand});
        t.push_back({"This is your partner, " + seatName(partner) + ".", kZoneOpponent + partner});
        t.push_back({"The auction: a bid names a number of tricks over six (1 to 7) and trumps (Clubs, Diamonds, "
                     "Hearts, Spades, or No Trumps, in that order upwards). Each bid must be higher than the last. "
                     "You may also pass, double an opponent's bid, or redouble their double. Three passes in a row "
                     "end it.",
                     kPointButtons});
        t.push_back({"The side with the last bid must win that many tricks plus six. The partner who first named "
                     "the trump suit is the declarer; after the first card is led, the declarer's partner (the "
                     "dummy) lays their cards face up, and the declarer plays them too.",
                     kPointNothing});
        t.push_back({"Contract, tricks, vulnerability and the score are shown here.", kPointSidebar});
        t.push_back({"Every call and card is written here.", kPointLog});
        t.push_back({"This line says what to do now. To bid, choose the level with Level - and Level +, then "
                     "click a suit or NT.",
                     kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        if (seat != controller(turn_)) return "Waiting for " + seatName(controller(turn_)) + ".";
        if (phase_ == kBidding) {
            const Shape sh = shapeOf(hands_[static_cast<size_t>(seat)]);
            std::string t = "You have " + std::to_string(sh.hcp) + " high card points" +
                            (sh.balanced ? " and a balanced hand. " : ". ");
            if (lastBidder_ < 0)
                t += "Nobody has bid yet. With 12 or more points, open: 1 No Trump with 15-17 and a balanced hand, "
                     "otherwise one of your longest suit (Hearts or Spades only with five or more). With less, "
                     "pass. ";
            else {
                t += "The last bid is " + bidName(lastLevel_, lastStrain_) + " by " + seatName(lastBidder_) +
                     (lastBidder_ == (seat + 2) % 4 ? " (your partner). " : ". ");
                if (lastBidder_ % 2 == seat % 2)
                    t += "Add your points to what your partner has shown: with 25 or more together aim for game "
                         "(3 No Trumps, 4 Hearts or 4 Spades, 5 Clubs or 5 Diamonds); with eight cards of a suit "
                         "between you, play in it. ";
                else
                    t += "The other side bid. You may bid a good five-card suit of your own, double, or pass. ";
            }
            return t + "Choose the level with Level - and Level +, then click a suit or NT; or Pass.";
        }
        const int hand = turn_;
        const int side = seat % 2;
        std::string t = "The contract is " + contractText() + ". ";
        if (side == declarer_ % 2)
            t += "Your side needs " + std::to_string(6 + level_) + " tricks and has " + std::to_string(won_[side]) + ". ";
        else
            t += "The declarers need " + std::to_string(6 + level_) + " tricks; your side needs " +
                 std::to_string(8 - level_) + " to beat them and has " + std::to_string(won_[side]) + ". ";
        if (hand != seat) t += "It is the dummy's turn: click one of the dummy's cards. ";
        return t + playHelp(hand, legalPlays(), rules(), (hand + 2) % 4, +1);
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        if (phase_ == kBidding) {
            const auto c = chooseCall(seat, level, rng);
            return {kCall, seat, {c.first, c.second}};
        }
        if (phase_ == kPlaying) {
            const auto legal = legalPlays();
            if (level >= 3 && legal.size() > 1) {
                std::vector<Action> cands;
                for (Card c : legal) cands.push_back({kPlay, seat, {c}});
                return searchBest(seat, cands, std::max(4, 36 / static_cast<int>(legal.size())), rng);
            }
            return {kPlay, seat, {heuristicPlay(level, rng)}};
        }
        return {};
    }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc;
        const bool seated = viewer >= 0 && viewer < 4;
        std::vector<int> counts(4);
        std::vector<std::string> line2(4);
        for (int s = 0; s < 4; ++s) {
            counts[static_cast<size_t>(s)] = static_cast<int>(hands_[static_cast<size_t>(s)].size());
            std::string l = std::string(s % 2 == 0 ? "Side A" : "Side B");
            if (vulnerable(s % 2)) l += " vul";
            if (phase_ == kBidding) {
                if (!lastCall_[s].empty()) l += "  " + lastCall_[s];
            } else if (phase_ == kPlaying) {
                if (s == declarer_) l += "  declarer";
                else if (s == dummy_) l += "  dummy";
                l += "  tricks " + std::to_string(won_[s % 2]);
            }
            if (s == dealer_) l += "  (dealer)";
            line2[static_cast<size_t>(s)] = l;
        }
        addTable(sc, viewer, 4, counts, line2, waitingOn()); // nobody once the game is over
        // Who the controller is playing for: the active plate is the hand to play.
        if (phase_ == kPlaying)
            for (SeatTag& t : sc.tags) t.active = t.seat == turn_;
        if (!trick_.empty()) addCentre(sc, viewer, 4, trick_, -1);
        else if (!lastTrick_.empty()) addCentre(sc, viewer, 4, lastTrick_, lastWinner_);

        const bool myCall = seated && phase_ != kOver && controller(turn_) == viewer;
        if (dummyUp_ && dummy_ != viewer) addDummy(sc, viewer, myCall && turn_ == dummy_);
        if (seated) {
            const auto shown = shownHand(viewer);
            std::function<bool(Card)> playable;
            if (phase_ == kPlaying && myCall) {
                if (turn_ == viewer) {
                    const auto legal = legalPlays();
                    playable = [legal](Card c) { return hasCard(legal, c); };
                } else {
                    playable = [](Card) { return false; };
                }
            }
            sc.zones.push_back(handZone(shown, playable, {}));
        }

        if (phase_ == kBidding) {
            if (myCall) {
                const int lv = chosenLevel(viewer, sel);
                sc.prompt = (lastBidder_ < 0 ? std::string("No bids yet. ")
                                             : "Last bid " + bidName(lastLevel_, lastStrain_) + " (" + seatName(lastBidder_) +
                                                   (doubled_ == 1 ? ", doubled). " : doubled_ == 2 ? ", redoubled). " : "). ")) +
                            "Your call: level " + std::to_string(lv) + ".";
                sc.buttons.push_back({kBtnDown, "Level -", lv > minLevel(viewer)});
                sc.buttons.push_back({kBtnUp, "Level +", lv < 7});
                for (int st = 0; st < 5; ++st)
                    sc.buttons.push_back({kBtnStrain + st, std::to_string(lv) + " " + (st == kNT ? "NT" : strainName(st, lv > 1)),
                                          callLegal(viewer, lv, st)});
                sc.buttons.push_back({kBtnPass, "Pass"});
                if (callLegal(viewer, 0, kCallDouble)) sc.buttons.push_back({kBtnDouble, "Double"});
                if (callLegal(viewer, 0, kCallRedouble)) sc.buttons.push_back({kBtnRedouble, "Redouble"});
            } else {
                sc.prompt = "Waiting for " + seatName(turn_) + " to call.";
            }
        } else if (phase_ == kPlaying) {
            if (myCall && turn_ == viewer)
                sc.prompt = trick_.empty() ? "Your lead." : "Your turn: follow suit if you can.";
            else if (myCall)
                sc.prompt = trick_.empty() ? "Lead from the dummy: click one of its cards."
                                           : "Play from the dummy: click one of its cards.";
            else
                sc.prompt = "Waiting for " + seatName(controller(turn_)) +
                            (turn_ == dummy_ ? " to play from the dummy." : ".");
        } else {
            sc.prompt = resultText();
        }

        // Once over, the counts have moved on to a round that isn't played:
        // show the last one, and the totals only.
        const bool over = phase_ == kOver;
        const std::string len = std::to_string(length());
        if (over) sc.sidebar.push_back(chicago() ? "Round " + len + " of " + len + ": all deals played" : "Rubber " + len + " of " + len + ": finished");
        else if (chicago()) sc.sidebar.push_back("Round " + std::to_string(roundsDone_ + 1) + ", deal " + std::to_string(chicagoDeal_ + 1) + " of 4");
        else sc.sidebar.push_back("Rubber " + std::to_string(roundsDone_ + 1) + " of " + len);
        if (phase_ == kPlaying) {
            sc.sidebar.push_back("Dealer: " + seatName(dealer_));
            sc.sidebar.push_back("Contract: " + contractText());
            sc.sidebar.push_back("   by " + seatName(declarer_) + ", needs " + std::to_string(6 + level_));
        } else if (phase_ == kBidding) {
            // The auction by seat, the dealer first: "Hugo: 1D, 3NT".
            if (calls_.empty()) sc.sidebar.push_back("Auction: no calls yet (" + seatName(dealer_) + " deals)");
            else sc.sidebar.push_back("Auction, the dealer first:");
            for (int i = 0; i < 4; ++i) {
                const int s = (dealer_ + i) % 4;
                std::string l;
                for (const auto& c : calls_)
                    if (c.first == s) l += (l.empty() ? "" : ", ") + callShort(c.second.first, c.second.second);
                if (!l.empty()) sc.sidebar.push_back("   " + seatName(s) + ": " + l);
            }
        }
        if (phase_ != kBidding) sc.sidebar.push_back("");
        for (int t = 0; t < 2; ++t) {
            sc.sidebar.push_back(std::string(t == 0 ? "Side A: " : "Side B: ") + tricks::pairName(*this, t, t + 2) +
                                 (vulnerable(t) && !over ? " (vul)" : ""));
            if (over)
                sc.sidebar.push_back("   " + countOf(total(t), "point"));
            else if (chicago())
                sc.sidebar.push_back("   " + std::to_string(total(t)) + " points, part-score " + std::to_string(below_[t]));
            else
                sc.sidebar.push_back("   " + std::to_string(total(t)) + " points; below " + std::to_string(below_[t]) +
                                     ", games " + std::to_string(games_[t]));
        }
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (phase_ == kOver || viewer < 0 || viewer > 3 || viewer != controller(turn_)) return r;
        Action a;
        if (p.kind == Pick::CardPick && phase_ == kPlaying) {
            const bool dummyCard = p.zone == kZoneDummy && turn_ == dummy_;
            const bool ownCard = p.zone == kZoneHand && turn_ == viewer;
            if (!dummyCard && !ownCard) return r;
            const auto shown = shownHand(turn_);
            if (p.index < 0 || p.index >= static_cast<int>(shown.size())) return r;
            a = {kPlay, viewer, {shown[static_cast<size_t>(p.index)]}};
        } else if (p.kind == Pick::ButtonPick && phase_ == kBidding) {
            const int lv = chosenLevel(viewer, sel);
            auto setLevel = [&](int v) {
                sel.clear();
                sel.push_back({Pick::ButtonPick, kLevelMark, std::clamp(v, minLevel(viewer), 7), kLevelMark});
            };
            switch (p.button) {
            case kBtnDown: setLevel(lv - 1); return r;
            case kBtnUp: setLevel(lv + 1); return r;
            case kBtnPass: a = {kCall, viewer, {0, kCallPass}}; break;
            case kBtnDouble: a = {kCall, viewer, {0, kCallDouble}}; break;
            case kBtnRedouble: a = {kCall, viewer, {0, kCallRedouble}}; break;
            default:
                if (p.button >= kBtnStrain && p.button < kBtnStrain + 5) a = {kCall, viewer, {lv, p.button - kBtnStrain}};
                else return r;
            }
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
        if (a.type == kCall) {
            applyCall(a.seat, a.args[0], a.args[1]);
            return;
        }
        const int hand = turn_;
        const Card c = a.args[0];
        removeCards(hands_[static_cast<size_t>(hand)], {c});
        note(seatName(hand) + (hand == dummy_ ? " (dummy) plays the " : " plays the ") + cardName(c) + ".");
        noteFollow(hand, c, rules());
        trick_.push_back({hand, c});
        if (!dummyUp_) {
            dummyUp_ = true;
            note(seatName(dummy_) + " lays down the dummy.");
        }
        if (trick_.size() < 4) {
            turn_ = (turn_ + 1) % 4;
            return;
        }
        const int w = tricks::winner(trick_, rules());
        ++won_[w % 2];
        ++gameTricks_[static_cast<size_t>(w)];
        note(seatName(w) + " wins the trick.");
        for (const Play& p : trick_) played_ |= tricks::bit(p.second);
        lastTrick_ = trick_;
        lastWinner_ = w;
        trick_.clear();
        turn_ = w;
        if (won_[0] + won_[1] == 13) endDeal();
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // Hidden: every hand but your own, and the dummy until it is laid down.
        std::vector<std::vector<Card*>> slots(4);
        for (int s = 0; s < 4; ++s) {
            if (s == seat || (dummyUp_ && s == dummy_)) continue;
            for (Card& c : hands_[static_cast<size_t>(s)]) slots[static_cast<size_t>(s)].push_back(&c);
        }
        shuffleHidden(slots, rules(), rng);
        honours_[0] = honours_[1] = 0; // worked out from the hidden hands: not known
    }

    Action normalAction(int seat, tabletop::Rng& rng) const override {
        if (phase_ == kPlaying) return {kPlay, seat, {heuristicPlay(2, rng)}};
        const auto c = chooseCall(seat, 2, rng);
        return {kCall, seat, {c.first, c.second}};
    }
    long long handValue(int seat) const override { return lastGain_[seat % 2] - lastGain_[1 - seat % 2]; }

private:
    // Scores: below_ is the current game's (rubber) or round's (Chicago) part-score.
    int below_[2] = {0, 0}, belowAll_[2] = {0, 0}, above_[2] = {0, 0}, games_[2] = {0, 0}, lastGain_[2] = {0, 0};
    int honours_[2] = {0, 0}, won_[2] = {0, 0};
    int dealer_ = 0, dealNo_ = 0, roundsDone_ = 0, chicagoDeal_ = 0, lastRoundWinner_ = -1;
    // The auction.
    std::vector<std::pair<int, std::pair<int, int>>> calls_; // (seat, call)
    std::string lastCall_[4];
    int lastLevel_ = 0, lastStrain_ = -1, lastBidder_ = -1, doubled_ = 0, passes_ = 0;
    // The contract.
    int level_ = 0, strain_ = -1, declarer_ = -1, dummy_ = -1;
    bool dummyUp_ = false;
    Phase phase_ = kBidding;

    bool chicago() const { return setup_.opt(kOptScoring) == 1; }
    int length() const {
        static const int v[] = {1, 2, 3};
        return v[std::clamp(setup_.opt(kOptLength), 0, 2)];
    }
    bool honoursOn() const { return setup_.opt(kOptHonours) == 0; }
    tricks::TrickRules rules() const { return rulesFor(strain_ < 0 ? kNT : strain_); }
    int controller(int hand) const { return phase_ == kPlaying && hand == dummy_ ? declarer_ : hand; }
    int total(int t) const { return belowAll_[t] + above_[t]; }

    bool vulnerable(int side) const {
        if (!chicago()) return games_[side] > 0;
        // Deal 1: nobody; 2 and 3: the dealer's side; 4: both.
        if (chicagoDeal_ == 0) return false;
        if (chicagoDeal_ == 3) return true;
        return side == dealer_ % 2;
    }

    int winningSide() const {
        if (total(0) != total(1)) return total(1) > total(0) ? 1 : 0;
        return lastRoundWinner_ >= 0 ? lastRoundWinner_ : 0;
    }

    std::string contractText() const {
        if (level_ == 0) return "none";
        return bidName(level_, strain_) + (doubled_ == 1 ? " doubled" : doubled_ == 2 ? " redoubled" : "");
    }
    static std::string callShort(int l, int k) {
        if (l == 0) return k == kCallPass ? "Pass" : k == kCallDouble ? "Double" : "Redouble";
        return shortBid(l, k);
    }

    bool callLegal(int seat, int l, int k) const {
        if (phase_ != kBidding || seat != turn_) return false;
        if (l == 0) {
            if (k == kCallPass) return true;
            if (k == kCallDouble) return lastBidder_ >= 0 && lastBidder_ % 2 != seat % 2 && doubled_ == 0;
            if (k == kCallRedouble) return lastBidder_ >= 0 && lastBidder_ % 2 == seat % 2 && doubled_ == 1;
            return false;
        }
        if (l < 1 || l > 7 || k < 0 || k > 4) return false;
        return lastBidder_ < 0 || rankOfBid(l, k) > rankOfBid(lastLevel_, lastStrain_);
    }
    // The lowest level at which some bid is still possible.
    int minLevel(int seat) const {
        for (int l = 1; l <= 7; ++l)
            if (callLegal(seat, l, kNT)) return l;
        return 7;
    }
    int chosenLevel(int seat, const std::vector<Pick>& sel) const {
        for (const Pick& p : sel)
            if (p.kind == Pick::ButtonPick && p.zone == kLevelMark) return std::clamp(p.index, minLevel(seat), 7);
        return minLevel(seat);
    }

    std::vector<Card> shownHand(int seat) const {
        const int t = strain_ >= 0 && strain_ < 4 ? strain_ : -1;
        auto h = hands_[static_cast<size_t>(seat)];
        static const int order[4] = {0, 1, 3, 2}; // clubs, diamonds, spades, hearts
        std::stable_sort(h.begin(), h.end(), [&](Card a, Card b) {
            auto key = [&](Card c) {
                int pos = order[suitOf(c) & 3];
                if (suitOf(c) == t) pos = 10;
                return pos * 20 + rankOf(c);
            };
            return key(a) < key(b);
        });
        return h;
    }

    void addDummy(Scene& sc, int viewer, bool clickable) const {
        // Replace the dummy's face-down fan with its cards face up.
        const int view = viewer < 0 ? 0 : viewer;
        sc.zones.erase(std::remove_if(sc.zones.begin(), sc.zones.end(),
                                      [&](const Zone& z) { return z.id == kZoneOpponent + dummy_; }),
                       sc.zones.end());
        const SeatPlace sp = seatPlace(dummy_, view, 4);
        Zone z;
        z.id = kZoneDummy;
        z.lay = Lay::Fan;
        z.label = "Dummy";
        const auto shown = shownHand(dummy_);
        const auto legal = clickable ? legalPlays() : std::vector<Card>{};
        for (Card c : shown) {
            SceneCard s{c, true};
            s.dim = !clickable || !hasCard(legal, c);
            z.cards.push_back(s);
        }
        if (sp.side == 2) {
            z.scale = 0.75f;
            z.w = 520;
        } else {
            z.scale = 0.6f;
            z.w = 250;
        }
        const Rect r = zoneRect(z);
        z.x = std::clamp(sp.x - r.w / 2, 4.0f, kScreenW - r.w - 4);
        z.y = sp.side == 2 ? sp.y - 12 : sp.y - 10;
        sc.zones.push_back(z);
    }

    void startDeal(bool sameDealer) {
        ++dealNo_;
        if (!sameDealer) dealer_ = (dealer_ + 1) % 4;
        std::vector<Card> deck = makeDeck();
        rng_.shuffle(deck);
        hands_.assign(4, {});
        for (size_t i = 0; i < deck.size(); ++i) hands_[(static_cast<size_t>(dealer_) + 1 + i) % 4].push_back(deck[i]);
        trick_.clear();
        lastTrick_.clear();
        lastWinner_ = -1;
        played_ = 0;
        voids_.assign(4, 0);
        calls_.clear();
        for (auto& c : lastCall_) c.clear();
        lastLevel_ = 0;
        lastStrain_ = lastBidder_ = -1;
        doubled_ = passes_ = 0;
        level_ = 0;
        strain_ = declarer_ = dummy_ = -1;
        dummyUp_ = false;
        won_[0] = won_[1] = 0;
        honours_[0] = honours_[1] = 0;
        phase_ = kBidding;
        turn_ = dealer_;
        note("Deal " + std::to_string(dealNo_) + ": " + seatName(dealer_) + " deals.");
    }

    void applyCall(int seat, int l, int k) {
        calls_.push_back({seat, {l, k}});
        lastCall_[seat] = callShort(l, k);
        if (l == 0 && k == kCallPass) {
            ++passes_;
            note(seatName(seat) + " passes.");
        } else if (l == 0) {
            doubled_ = k == kCallDouble ? 1 : 2;
            passes_ = 0;
            note(seatName(seat) + (k == kCallDouble ? " doubles." : " redoubles."));
        } else {
            lastLevel_ = l;
            lastStrain_ = k;
            lastBidder_ = seat;
            doubled_ = 0;
            passes_ = 0;
            note(seatName(seat) + " bids " + bidName(l, k) + ".");
        }
        if (lastBidder_ < 0 && passes_ == 4) {
            note("All four pass: the cards are dealt again.");
            ++handsDone_;
            lastGain_[0] = lastGain_[1] = 0;
            startDeal(chicago()); // Chicago: the same dealer deals again
            return;
        }
        if (lastBidder_ >= 0 && passes_ == 3) {
            level_ = lastLevel_;
            strain_ = lastStrain_;
            const int side = lastBidder_ % 2;
            for (const auto& c : calls_)
                if (c.first % 2 == side && c.second.first > 0 && c.second.second == strain_) {
                    declarer_ = c.first;
                    break;
                }
            dummy_ = (declarer_ + 2) % 4;
            phase_ = kPlaying;
            turn_ = (declarer_ + 1) % 4;
            countHonours();
            note("The contract is " + contractText() + ", played by " + seatName(declarer_) + ". " +
                 seatName(turn_) + " leads.");
            return;
        }
        turn_ = (turn_ + 1) % 4;
    }

    void countHonours() {
        honours_[0] = honours_[1] = 0;
        if (!honoursOn()) return;
        for (int s = 0; s < 4; ++s) {
            const auto& h = hands_[static_cast<size_t>(s)];
            if (strain_ == kNT) {
                int aces = 0;
                for (Card c : h) aces += rankOf(c) == kAce;
                if (aces == 4) honours_[s % 2] += 150;
            } else {
                int n = 0;
                for (Card c : h) n += suitOf(c) == strain_ && rankOf(c) >= 10;
                if (n == 5) honours_[s % 2] += 150;
                else if (n == 4) honours_[s % 2] += 100;
            }
        }
    }

    std::vector<Card> legalPlays() const {
        const auto& hand = hands_[static_cast<size_t>(turn_)];
        if (trick_.empty()) return hand;
        return tricks::mayFollow(hand, suitOf(trick_[0].second), rules());
    }

    void endDeal() {
        ++handsDone_;
        const int ds = declarer_ % 2, os = 1 - ds;
        const bool vul = vulnerable(ds);
        int belowPts = 0;
        const int pts = partners::bridgeContractScore(level_, strain_, doubled_, vul, won_[ds], &belowPts);
        int gain[2] = {0, 0};
        std::ostringstream sum;
        sum << "End of deal " << dealNo_ << "\n\n" << contractText() << " by " << seatName(declarer_)
            << (vul ? " (vulnerable)" : "") << ": " << countOf(won_[ds], "trick") << ".\n";
        const std::string dn = tricks::pairName(*this, ds, ds + 2), on = tricks::pairName(*this, os, os + 2);
        if (pts >= 0) {
            const int aboveP = pts - belowPts;
            below_[ds] += belowPts;
            belowAll_[ds] += belowPts;
            above_[ds] += aboveP;
            gain[ds] += pts;
            // The points above the line, part by part (as bridgeContractScore adds them).
            const int over = won_[ds] - 6 - level_;
            const int insult = doubled_ == 2 ? 100 : doubled_ == 1 ? 50 : 0;
            const int slam = level_ == 6 ? (vul ? 750 : 500) : level_ == 7 ? (vul ? 1500 : 1000) : 0;
            const int overPts = aboveP - insult - slam;
            sum << dn << " make it: " << belowPts << " for the contract";
            if (over > 0) sum << ", " << overPts << " for " << countOf(over, "overtrick");
            if (insult) sum << ", " << insult << " for making it " << (doubled_ == 2 ? "redoubled" : "doubled");
            if (slam) sum << ", " << slam << " for a " << (level_ == 7 ? "grand" : "small") << " slam";
            sum << ".\n";
            note(dn + " make " + contractText() + " with " + countOf(won_[ds], "trick") + ".");
        } else {
            above_[os] += -pts;
            gain[os] += -pts;
            sum << dn << " are " << (6 + level_ - won_[ds]) << " down: " << on << " score " << -pts << ".\n";
            note(dn + " go " + std::to_string(6 + level_ - won_[ds]) + " down.");
        }
        for (int t = 0; t < 2; ++t)
            if (honours_[t]) {
                above_[t] += honours_[t];
                gain[t] += honours_[t];
                sum << tricks::pairName(*this, t, t + 2) << " score " << honours_[t] << " for honours.\n";
            }
        bool roundOver = false;
        if (chicago()) {
            if (below_[ds] >= 100 && pts >= 0) {
                const int bonus = vul ? 500 : 300;
                above_[ds] += bonus;
                gain[ds] += bonus;
                sum << dn << " make a game: " << bonus << ".\n";
                below_[0] = below_[1] = 0;
            } else if (pts >= 0 && belowPts > 0 && chicagoDeal_ == 3) {
                above_[ds] += 100;
                gain[ds] += 100;
                sum << dn << " score 100 for a part-score on the last deal.\n";
            }
            if (++chicagoDeal_ == 4) {
                roundOver = true;
                chicagoDeal_ = 0;
                below_[0] = below_[1] = 0;
                lastRoundWinner_ = total(1) > total(0) ? 1 : 0;
            }
        } else if (below_[ds] >= 100 && pts >= 0) {
            ++games_[ds];
            below_[0] = below_[1] = 0;
            sum << dn << " win a game.\n";
            if (games_[ds] == 2) {
                const int bonus = games_[os] == 0 ? 700 : 500;
                above_[ds] += bonus;
                gain[ds] += bonus;
                sum << dn << " win the rubber: " << bonus << ".\n";
                note(dn + " win the rubber.");
                games_[0] = games_[1] = 0;
                roundOver = true;
                lastRoundWinner_ = ds;
            }
        }
        lastGain_[0] = gain[0];
        lastGain_[1] = gain[1];
        if (roundOver) ++roundsDone_;
        sum << "\nScore: " << tricks::pairName(*this, 0, 2) << " " << total(0) << ", " << tricks::pairName(*this, 1, 3)
            << " " << total(1) << ".";
        if (roundsDone_ >= length()) {
            phase_ = kOver;
            sum << "\n\n" << resultText();
            note(resultText());
            notePause(sum.str());
            return;
        }
        notePause(sum.str());
        startDeal(false);
    }

    // ---- Computer players: bidding ------------------------------------------
    // A simple natural system (docs/rules/bridge.md): open 12+, 1NT 15-17
    // balanced, 2NT 20-21, five-card majors, weak twos; overcalls, takeout
    // doubles; then the partnership adds up its points and fit and places
    // the contract.

    struct Shown {
        int minHcp = 0, maxHcp = 40;
        int minLen[4] = {0, 0, 0, 0};
        bool balanced = false, bid = false, takeout = false;
    };

    // What `seat` has shown by its calls, read the way this system means them.
    Shown shownBy(int seat) const {
        Shown sh;
        bool anyBid = false;
        int sideBids[2] = {0, 0};
        int myBids = 0, prevLevel = 0, prevStrain = -1;
        for (const auto& [s, call] : calls_) {
            const int l = call.first, k = call.second;
            const int side = s % 2;
            if (s == seat) {
                const bool partnerBid = sideBids[side] > myBids;
                if (l == 0 && k == kCallPass) {
                    if (!anyBid) sh.maxHcp = std::min(sh.maxHcp, 11);
                    else if (partnerBid && myBids == 0) sh.maxHcp = std::min(sh.maxHcp, 5);
                } else if (l == 0 && k == kCallDouble) {
                    if (sideBids[side] == 0 && prevLevel <= 2) {
                        sh.minHcp = std::max(sh.minHcp, 12);
                        sh.takeout = true;
                    }
                } else if (l > 0) {
                    const bool jump = prevLevel > 0 && l > prevLevel + (k > prevStrain ? 0 : 1);
                    if (!anyBid) { // opening
                        if (k == kNT) {
                            sh.balanced = true;
                            sh.minHcp = l == 1 ? 15 : 20;
                            sh.maxHcp = l == 1 ? 17 : 21;
                        } else if (l == 1) {
                            sh.minHcp = 12;
                            sh.maxHcp = 21;
                            sh.minLen[k] = k >= kHearts ? 5 : 3;
                        } else {
                            sh.minHcp = 5;
                            sh.maxHcp = 10;
                            sh.minLen[k] = l == 2 ? 6 : 7;
                        }
                    } else if (sideBids[side] == 0) { // overcall
                        if (k == kNT) {
                            sh.balanced = true;
                            sh.minHcp = 15;
                            sh.maxHcp = 18;
                        } else {
                            sh.minHcp = std::max(sh.minHcp, l == 1 ? 8 : 10);
                            sh.maxHcp = std::min(sh.maxHcp, 16);
                            sh.minLen[k] = std::max(sh.minLen[k], 5);
                        }
                    } else { // responses and rebids
                        sh.minHcp = std::max(sh.minHcp, myBids == 0 ? 6 : sh.minHcp);
                        if (jump) sh.minHcp += 4;
                        if (k == kNT) {
                            if (myBids == 0) {
                                sh.maxHcp = std::min(sh.maxHcp, l == 1 ? 10 : l == 2 ? 12 : 15);
                                sh.minHcp = std::max(sh.minHcp, l == 1 ? 6 : l == 2 ? 11 : 13);
                            }
                            sh.balanced = true;
                        } else {
                            sh.minLen[k] = std::max(sh.minLen[k] + (sh.minLen[k] > 0 ? 1 : 0), 4);
                            sh.minLen[k] = std::min(sh.minLen[k], 7);
                        }
                    }
                    ++myBids;
                    sh.bid = true;
                }
            }
            if (l > 0) {
                anyBid = true;
                ++sideBids[side];
                prevLevel = l;
                prevStrain = k;
            }
        }
        if (sh.maxHcp < sh.minHcp) sh.maxHcp = sh.minHcp;
        return sh;
    }

    std::pair<int, int> chooseCall(int seat, int level, tabletop::Rng& rng) const {
        const auto pass = std::make_pair(0, kCallPass);
        const auto& hand = hands_[static_cast<size_t>(seat)];
        Shape me = shapeOf(hand);
        if (level <= 1) {
            me.hcp += rng.below(5) - 2; // a beginner misjudges
            if (rng.below(6) == 0) return pass;
        }
        int dist = 0;
        for (int l : me.len) dist += std::max(0, l - 4);
        const int pts = me.hcp + dist;
        const int partner = (seat + 2) % 4, side = seat % 2;
        auto ok = [&](int l, int k) { return callLegal(seat, l, k); };
        auto cheapest = [&](int k) {
            for (int l = 1; l <= 7; ++l)
                if (ok(l, k)) return l;
            return 8;
        };
        bool sideBid = false, oppBid = false, partnerBid = false;
        int oppSuits = 0; // suits the other side has bid
        for (const auto& [s, call] : calls_)
            if (call.first > 0) {
                (s % 2 == side ? sideBid : oppBid) = true;
                if (s % 2 != side && call.second < 4) oppSuits |= 1 << call.second;
                if (s == partner) partnerBid = true;
            }
        auto longest = [&](bool majorsFirst) {
            int best = 0;
            for (int k = 1; k < 4; ++k)
                if (me.len[k] > me.len[best] || (me.len[k] == me.len[best] && (majorsFirst || k < 2))) best = k;
            return best;
        };

        // Penalty doubles and redoubles.
        if (lastBidder_ >= 0 && lastBidder_ % 2 != side && doubled_ == 0 && level >= 2 && sideBid) {
            const Shown p = shownBy(partner);
            const int ours = me.hcp + p.minHcp;
            const int theirTrumps = lastStrain_ < 4 ? me.len[lastStrain_] : 0;
            if (lastLevel_ >= 3 && ours >= 23 && (theirTrumps >= 4 || lastLevel_ >= 4)) return {0, kCallDouble};
        }
        if (doubled_ == 1 && lastBidder_ % 2 == side && level >= 2) {
            const Shown p = shownBy(partner);
            if (pts + p.minHcp >= 30 && lastLevel_ <= 4) return {0, kCallRedouble};
        }

        // Opening.
        if (!sideBid && !oppBid) {
            if (me.balanced && me.hcp >= 15 && me.hcp <= 17) return {1, kNT};
            if (me.balanced && me.hcp >= 20 && me.hcp <= 21) return {2, kNT};
            if (me.hcp >= 12 || (me.hcp >= 11 && pts >= 13)) {
                if (me.len[kSpades] >= 5 && me.len[kSpades] >= me.len[kHearts]) return {1, kSpades};
                if (me.len[kHearts] >= 5) return {1, kHearts};
                return {1, me.len[kDiamonds] > me.len[kClubs] || (me.len[kDiamonds] == 4 && me.len[kClubs] == 4) ? kDiamonds : kClubs};
            }
            if (me.hcp >= 5 && me.hcp <= 10) {
                for (int k = 3; k >= 0; --k) {
                    int honours = 0;
                    for (Card c : hand) honours += suitOf(c) == k && rankOf(c) >= kQueen;
                    if (me.len[k] >= 7 && honours >= 1 && ok(3, k)) return {3, k};
                    if (me.len[k] == 6 && k != kClubs && honours >= 1 && ok(2, k)) return {2, k};
                }
            }
            return pass;
        }
        // Overcalls and takeout doubles, while our side hasn't bid.
        if (!sideBid) {
            const Shown p = shownBy(partner);
            if (!p.takeout) {
                if (me.balanced && me.hcp >= 15 && me.hcp <= 18 && ok(1, kNT)) return {1, kNT};
                const int k = longest(true);
                if (k != lastStrain_ && me.len[k] >= 5) {
                    const int l = cheapest(k);
                    if (l == 1 && pts >= 8 && me.hcp <= 16) return {1, k};
                    if (l == 2 && pts >= 11 && me.hcp <= 16 && (me.len[k] >= 6 || me.hcp >= 12)) return {2, k};
                }
                if (me.hcp >= 12 && lastLevel_ <= 2 && lastStrain_ < 4 && me.len[lastStrain_] <= 2 &&
                    ok(0, kCallDouble))
                    return {0, kCallDouble};
                return pass;
            }
            // Partner doubled for takeout: name our longest other suit.
            if (lastBidder_ % 2 == side) return pass;
            int best = -1;
            for (int k = 3; k >= 0; --k)
                if (k != lastStrain_ && (best < 0 || me.len[k] > me.len[best])) best = k;
            const int l = cheapest(best);
            if (me.hcp + 13 >= 25 && me.len[best] >= 5 && best >= kHearts && ok(4, best)) return {4, best};
            if (l <= 3) return {l, best};
            return pass;
        }

        // Our side has bid: add up and place the contract.
        const Shown p = shownBy(partner);
        const int pEst = p.bid ? p.minHcp + std::max(0, std::min(p.maxHcp, p.minHcp + 9) - p.minHcp) / 3 : std::min(p.maxHcp, 4);
        const int combined = (partnerBid ? pts : me.hcp) + pEst;
        int fitLen[4];
        for (int k = 0; k < 4; ++k) fitLen[k] = me.len[k] + p.minLen[k];
        int strain = -1;
        if (partnerBid || p.bid) {
            for (int k : {kSpades, kHearts})
                if (fitLen[k] >= 8 && (strain < 0 || fitLen[k] > fitLen[strain])) strain = k;
            if (strain < 0) {
                int minor = -1;
                for (int k : {kDiamonds, kClubs})
                    if (fitLen[k] >= 8 && (minor < 0 || fitLen[k] > fitLen[minor])) minor = k;
                if ((p.balanced || me.balanced) && (minor < 0 || combined < 29)) strain = kNT;
                else if (minor >= 0) strain = minor;
            }
        }
        if (strain < 0) {
            const int k = longest(true);
            if (me.len[k] >= 6 && !(oppSuits & (1 << k))) strain = k;
        }
        // The level we aim for.
        int target;
        auto gameLevel = [](int st) { return st == kNT ? 3 : st >= kHearts ? 4 : 5; };
        if (combined >= 37) target = 7;
        else if (combined >= 33) target = 6;
        else if (combined >= 25 && strain >= 0 && (strain >= kHearts || combined >= 28)) target = gameLevel(strain);
        else if (combined >= 25 && strain >= 0) target = 3;
        else if (combined >= 23) target = strain == kNT ? 2 : 3;
        else {
            const int fit = strain >= 0 && strain < 4 ? fitLen[strain] : 0;
            target = strain == kNT ? (combined >= 20 ? 1 : 0) : fit >= 9 ? 3 : fit >= 8 || me.len[std::max(0, strain)] >= 6 ? 2 : 1;
            if (combined < 18 && !partnerBid) target = 0;
        }
        // Respect a partner who has already placed the contract.
        if (lastBidder_ == partner && lastLevel_ >= gameLevel(lastStrain_) && target < 6) return pass;
        if (lastBidder_ == partner && strain == lastStrain_ && lastLevel_ >= target) return pass;
        if (lastBidder_ == seat && strain == lastStrain_) return pass;

        if (strain >= 0) {
            const int c = cheapest(strain);
            if (c <= target) {
                const bool place = target >= gameLevel(strain) || (strain < 4 && fitLen[strain] >= 8);
                return {place ? target : c, strain};
            }
        } else {
            // No fit yet: show a new four-card suit, or bid no trumps.
            const int reach = combined >= 22 ? 3 : combined >= 18 ? 2 : 1;
            int best = -1;
            for (int k = 3; k >= 0; --k) {
                if (me.len[k] < 4 || (oppSuits & (1 << k))) continue;
                if (cheapest(k) > reach) continue;
                if (best < 0 || me.len[k] > me.len[best]) best = k;
            }
            if (best >= 0 && (partnerBid || me.len[best] >= 5)) return {cheapest(best), best};
            const int nt = cheapest(kNT);
            if (combined >= 25 && nt <= 3) return {3, kNT};
            if (nt <= reach - 1 + (combined >= 20 ? 1 : 0) && partnerBid) return {nt, kNT};
        }
        // Facing an opening bid with 6 or more points, keep the bidding open.
        if (partnerBid && !p.takeout && me.hcp >= 6 && lastBidder_ == partner && shownBy(seat).bid == false) {
            const int nt = cheapest(kNT);
            if (nt <= 1) return {1, kNT};
        }
        return pass;
    }

    // ---- Computer players: card play ----------------------------------------

    Card heuristicPlay(int level, tabletop::Rng& rng) const {
        const int hand = turn_;
        tricks::PlayView v;
        v.hand = &hands_[static_cast<size_t>(hand)];
        v.legal = legalPlays();
        v.trick = &trick_;
        v.rules = rules();
        v.seat = hand;
        v.partner = (hand + 2) % 4;
        v.inTrick = 4;
        // The controller sees its own hand and the dummy (once it is down).
        const int who = controller(hand);
        tricks::Mask known = tricks::maskOf(hands_[static_cast<size_t>(who)]);
        if (dummyUp_) known |= tricks::maskOf(hands_[static_cast<size_t>(dummy_)]);
        v.unseen = unseenBy(hand, ~tricks::Mask(0), known);
        return tricks::choosePlay(v, +1, level, rng);
    }

    friend std::vector<int> partners::bridgeScores(const Match& m);
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Bridge>(s); }

} // namespace

namespace partners {
std::unique_ptr<Match> rigBridge(const Setup& s, const tricks::Rig& r) { return std::make_unique<Bridge>(s, r); }
std::vector<int> bridgeScores(const Match& m) { return static_cast<const Bridge&>(m).scoreList(); }

int bridgeContractScore(int level, int strain, int doubled, bool vul, int tricks, int* below) {
    const int need = 6 + level;
    const int mult = doubled == 2 ? 4 : doubled == 1 ? 2 : 1;
    if (tricks >= need) {
        const int perTrick = strain <= kDiamonds ? 20 : 30;
        const int b = (strain == kNT ? 40 + 30 * (level - 1) : perTrick * level) * mult;
        const int over = tricks - need;
        int above = 0;
        if (doubled == 0) above += over * perTrick;
        else above += over * (vul ? 200 : 100) * (doubled == 2 ? 2 : 1);
        if (doubled) above += doubled == 2 ? 100 : 50;
        if (level == 6) above += vul ? 750 : 500;
        if (level == 7) above += vul ? 1500 : 1000;
        if (below) *below = b;
        return b + above;
    }
    if (below) *below = 0;
    const int down = need - tricks;
    int pen = 0;
    if (doubled == 0) {
        pen = down * (vul ? 100 : 50);
    } else {
        for (int i = 1; i <= down; ++i) {
            if (vul) pen += i == 1 ? 200 : 300;
            else pen += i == 1 ? 100 : i <= 3 ? 200 : 300;
        }
        if (doubled == 2) pen *= 2;
    }
    return -pen;
}
} // namespace partners

const GameInfo& bridgeInfo() {
    static const GameInfo info{
        "bridge",
        "Contract Bridge",
        "Trick-taking",
        "Partners bid a contract, then make it.",
        4,
        4,
        4,
        false,
        {
            {"scoring", "Scoring", "Rubber bridge, or Chicago: rounds of four deals with set vulnerability.",
             {"Rubber", "Chicago"}, 0},
            {"length", "Length", "How many rubbers (or Chicago rounds of four deals) the game lasts.",
             {"1", "2", "3"}, 0},
            {"honours", "Honours", "Bonuses for holding four or five top trumps (or four Aces in no trumps).",
             {"Count", "Don't count"}, 0},
        },
        &create,
        23, // tutorialSeed: you deal and open the bidding with 14 points
    };
    return info;
}

} // namespace ct
