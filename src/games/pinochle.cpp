// Pinochle (docs/rules/pinochle.md): four-handed partnership auction
// Pinochle with one 48-card pack (two of each 9, J, Q, K, 10, A per suit).
// An auction for the right to name trumps, four cards passed each way
// between the declarer and partner, meld, then twelve tricks where you must
// follow suit, beat the winning card when you can and trump when void.
#include <algorithm>
#include <array>
#include <sstream>

#include "cards/table.hpp"
#include "families/partners/partners.hpp"
#include "families/tricks/trickmatch.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using tricks::Play;

enum Opt { kOptTarget, kOptMinBid, kOptPass, kOptHigher, kOptRunExtra, kOptAllPass };
enum ActType { kBid = 0, kTrump = 1, kGive = 2, kThrowIn = 3, kPlay = 4 };
enum Phase { kBidding, kNaming, kPassing, kReturning, kPlaying, kOver };
enum ButtonId { kBtnPass = 1, kBtnDown = 2, kBtnUp = 3, kBtnUp50 = 4, kBtnBid = 5, kBtnGive = 6, kBtnThrow = 7, kBtnSuit = 10 };
constexpr int kZoneMeld = 100;   // + seat: the meld laid out during the first trick
constexpr int kBidMark = -9;     // the chosen bid amount, kept in the selection
constexpr int kMaxBid = 2000;
constexpr int kTrickPoints = 250; // counters (24 x 10) and the last trick (10)

const int kRanks[6] = {9, kJack, kQueen, kKing, 10, kAce}; // low to high

int pinPower(Card c, int) {
    switch (rankOf(c)) {
    case 9: return 1;
    case kJack: return 2;
    case kQueen: return 3;
    case kKing: return 4;
    case 10: return 5;
    case kAce: return 6;
    default: return 0;
    }
}
tricks::TrickRules rulesFor(int trump) { return tricks::TrickRules{trump, nullptr, &pinPower}; }
int counter(Card c) { return rankOf(c) == kAce || rankOf(c) == 10 || rankOf(c) == kKing ? 10 : 0; }

std::vector<Card> pinochleDeck() {
    std::vector<Card> d;
    for (int k = 0; k < 2; ++k)
        for (int s = 0; s < 4; ++s)
            for (int r : kRanks) d.push_back(makeCard(s, r));
    return d;
}

struct Meld {
    int points = 0, dix = 0; // dix: the part from nines of trumps
    std::vector<Card> cards; // every card used, once each
    std::vector<std::string> parts;
};

Meld computeMeld(const std::vector<Card>& hand, int trump, bool extraMarriages) {
    Meld m;
    int cnt[52] = {};
    for (Card c : hand)
        if (c >= 0 && c < 52) ++cnt[c];
    int used[52] = {};
    auto use = [&](Card c, int n) { used[c] = std::max(used[c], n); };
    auto C = [&](int s, int r) { return cnt[makeCard(s, r)]; };
    auto add = [&](int pts, const std::string& what) {
        m.points += pts;
        m.parts.push_back(what + " " + std::to_string(pts));
    };
    if (trump >= 0) {
        const int t = trump;
        const int runs = std::min({C(t, kAce), C(t, 10), C(t, kKing), C(t, kQueen), C(t, kJack)});
        const int k = C(t, kKing), q = C(t, kQueen);
        if (runs == 2) {
            add(1500, "Double run");
            for (int r : {kAce, 10, kKing, kQueen, kJack}) use(makeCard(t, r), 2);
        } else if (runs == 1) {
            add(150, "Run");
            for (int r : {kAce, 10, kKing, kQueen, kJack}) use(makeCard(t, r), 1);
            const int extra = extraMarriages ? (k - 1) + (q - 1) : std::min(k, q) - 1;
            for (int i = 0; i < extra; ++i) add(40, "Royal marriage");
            if (extra > 0) {
                use(makeCard(t, kKing), extraMarriages ? k : 2);
                use(makeCard(t, kQueen), extraMarriages ? q : 2);
            }
        } else {
            const int n = std::min(k, q);
            for (int i = 0; i < n; ++i) add(40, "Royal marriage");
            use(makeCard(t, kKing), n);
            use(makeCard(t, kQueen), n);
        }
        const int nines = C(t, 9);
        for (int i = 0; i < nines; ++i) {
            add(10, "Dix");
            m.dix += 10;
        }
        use(makeCard(t, 9), nines);
    }
    for (int s = 0; s < 4; ++s) {
        if (s == trump) continue;
        const int n = std::min(C(s, kKing), C(s, kQueen));
        for (int i = 0; i < n; ++i) add(20, std::string("Marriage in ") + suitName(s));
        use(makeCard(s, kKing), n);
        use(makeCard(s, kQueen), n);
    }
    const std::pair<int, int> arounds[4] = {{kAce, 100}, {kKing, 80}, {kQueen, 60}, {kJack, 40}};
    for (const auto& [r, v] : arounds) {
        const int n = std::min({C(0, r), C(1, r), C(2, r), C(3, r)});
        if (n == 0) continue;
        add(n == 2 ? v * 10 : v, std::string(n == 2 ? "Double " : "") + rankName(r) + "s around");
        for (int s = 0; s < 4; ++s) use(makeCard(s, r), n);
    }
    const Card qs = makeCard(kSpades, kQueen), jd = makeCard(kDiamonds, kJack);
    const int pin = std::min(cnt[qs], cnt[jd]);
    if (pin == 2) add(300, "Double pinochle");
    else if (pin == 1) add(40, "Pinochle");
    use(qs, pin);
    use(jd, pin);
    for (Card c = 0; c < 52; ++c)
        for (int i = 0; i < used[c]; ++i) m.cards.push_back(c);
    return m;
}

class Pinochle : public tricks::TrickMatch {
public:
    explicit Pinochle(const Setup& s) : TrickMatch(s) {
        dealer_ = rng_.below(4);
        startHand();
    }

    Pinochle(const Setup& s, const tricks::Rig& r) : TrickMatch(s) {
        dealer_ = (r.dealer + 3) % 4;
        if (r.scores.size() >= 2) scores_[0] = r.scores[0], scores_[1] = r.scores[1];
        startHand();
        hands_ = r.hands;
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Pinochle>(*this); }
    bool cardSummaries() const override { return true; } // the meld as cards in the end-of-hand box
    std::vector<int> scoreList() const { return {scores_[0], scores_[1]}; }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        if (phase_ == kOver) return {};
        return {turn_};
    }

    bool isLegal(const Action& a) const override {
        if (a.seat < 0 || a.seat > 3 || a.seat != turn_ || phase_ == kOver) return false;
        const auto& hand = hands_[static_cast<size_t>(a.seat)];
        switch (a.type) {
        case kBid:
            if (phase_ != kBidding || a.args.size() != 1) return false;
            if (a.args[0] == 0) return mayPass(a.seat);
            return a.args[0] >= minBidNow() && a.args[0] <= kMaxBid && a.args[0] % 10 == 0;
        case kTrump: return phase_ == kNaming && a.args.size() == 1 && a.args[0] >= 0 && a.args[0] < 4;
        case kGive:
            return (phase_ == kPassing || phase_ == kReturning) && static_cast<int>(a.args.size()) == passCount() &&
                   hasAll(hand, a.args);
        case kThrowIn: return mayThrowIn(a.seat) && a.args.empty();
        case kPlay: return phase_ == kPlaying && a.args.size() == 1 && hasCard(legalPlays(a.seat), a.args[0]);
        }
        return false;
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (seat != turn_ || phase_ == kOver) return v;
        switch (phase_) {
        case kBidding:
            if (mayPass(seat)) v.push_back({kBid, seat, {0}});
            for (int b = minBidNow(); b <= kMaxBid; b += 10) v.push_back({kBid, seat, {b}});
            break;
        case kNaming:
            for (int s = 0; s < 4; ++s) v.push_back({kTrump, seat, {s}});
            break;
        case kPassing:
        case kReturning: {
            // Every distinct set of passCount() cards (duplicates count once).
            auto h = hands_[static_cast<size_t>(seat)];
            std::sort(h.begin(), h.end());
            std::vector<Card> cur;
            const size_t need = static_cast<size_t>(passCount());
            auto rec = [&](auto&& self, size_t from) -> void {
                if (cur.size() == need) {
                    v.push_back({kGive, seat, cur});
                    return;
                }
                for (size_t i = from; i < h.size(); ++i) {
                    if (i > from && h[i] == h[i - 1]) continue;
                    cur.push_back(h[i]);
                    self(self, i + 1);
                    cur.pop_back();
                }
            };
            rec(rec, 0);
            break;
        }
        case kPlaying: {
            if (mayThrowIn(seat)) v.push_back({kThrowIn, seat, {}});
            auto l = legalPlays(seat);
            std::sort(l.begin(), l.end());
            l.erase(std::unique(l.begin(), l.end()), l.end());
            for (Card c : l) v.push_back({kPlay, seat, {c}});
            break;
        }
        case kOver: break;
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
        // Both past the target: the side that bid the last hand wins, whatever the scores.
        const bool both = scores_[0] >= target() && scores_[1] >= target();
        return tricks::pairName(*this, w, w + 2) + " win " + std::to_string(scores_[w]) + " to " +
               std::to_string(scores_[1 - w]) +
               (both ? ": both sides passed " + std::to_string(target()) + ", and the bidders win!" : "!");
    }

    std::vector<ResultLine> resultLines() const override {
        const int w = winningSide();
        auto out = resultSides({{{w, w + 2}, countOf(scores_[w], "point")}, {{1 - w, 3 - w}, countOf(scores_[1 - w], "point")}});
        // The game never ends level unless both passed the target, and then the bidders win.
        if (out.size() == 2) out[1].place = 2;
        return out;
    }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int v = std::max(0, viewer), partner = (v + 2) % 4;
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Pinochle. You and " + seatName(partner) + " (opposite you) play against " +
                         tricks::pairName(*this, (v + 1) % 4, (v + 3) % 4) +
                         ". The pack has 48 cards: two each of the 9, Jack, Queen, King, 10 and Ace of every suit. "
                         "You score for groups of cards in your hand (meld) and for the Aces, 10s and Kings you win "
                         "in tricks. The first side to " +
                         std::to_string(target()) + " points wins.",
                     kPointNothing});
        t.push_back({"These are your 12 cards. In Pinochle the 10 ranks just below the Ace: A, 10, K, Q, J, 9.",
                     kZoneHand});
        t.push_back({"This is your partner, " + seatName(partner) + ". Your meld and your tricks are added together.",
                     kZoneOpponent + partner});
        t.push_back({"First comes the auction. Each bid is the number of points your side promises to make with "
                     "meld and tricks together (at least " +
                         std::to_string(minBid()) +
                         ", in steps of 10). Pass and you are out of the auction. The highest bidder names trumps." +
                         (passCount() > 0 ? " Then their partner passes them " + std::to_string(passCount()) +
                                                " cards, and they pass " + std::to_string(passCount()) + " back."
                                          : ""),
                     kPointButtons});
        t.push_back({"Meld: a run (A, 10, K, Q, J of trumps) 150; a marriage (K and Q of a suit) 20, or 40 in "
                     "trumps; a pinochle (Queen of Spades and Jack of Diamonds) 40; an Ace of every suit 100, a "
                     "King of every suit 80, Queens 60, Jacks 40; the 9 of trumps (the dix) 10. Everyone's meld is "
                     "shown on the table during the first trick.",
                     kPointNothing});
        t.push_back({"In play you must follow suit, and beat the winning card if you can. With none of the suit led "
                     "you must play a trump. Aces, 10s and Kings won in tricks count 10 each, and the last trick 10 "
                     "more: 250 in all.",
                     kPointNothing});
        t.push_back({"If the bidders' meld and tricks reach the bid they score them all; if not, the bid is taken "
                     "off their score. Bids, meld and scores are shown here and on the name plates.",
                     kPointSidebar});
        t.push_back({"Every bid, meld and trick is written here.", kPointLog});
        t.push_back({"This line says what to do now.", kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        if (seat != turn_) return "Waiting for " + seatName(turn_) + ".";
        const int partner = (seat + 2) % 4;
        switch (phase_) {
        case kBidding: {
            std::string t;
            if (highBidder_ < 0) t = "Nobody has bid yet. ";
            else
                t = "The highest bid is " + std::to_string(highBid_) + " by " + seatName(highBidder_) +
                    (highBidder_ == partner ? " (your partner). " : ". ");
            if (!mayPass(seat))
                t += "Everyone else passed, so you must take the bid at " + std::to_string(minBidNow()) +
                     " or more. ";
            else
                t += "Bid at least " + std::to_string(minBidNow()) + " (use - and + to choose), or pass. ";
            const int s = bestTrump(seat);
            t += "Your best trumps look like " + suitWord(s) + ", with " +
                 std::to_string(computeMeld(hands_[static_cast<size_t>(seat)], s, extraMarriages()).points) +
                 " in meld. ";
            return t + "Rule of thumb: your side usually takes about 150 of the 250 trick points when it names "
                       "trumps, and your partner adds some meld, so bid up to your meld plus about 150-200.";
        }
        case kNaming:
            return "You won the auction at " + std::to_string(highBid_) +
                   ". Name trumps: usually your longest suit, especially one with a run (A, 10, K, Q, J), "
                   "which is worth 150 in meld.";
        case kPassing:
            return seatName(declarer_) + " (your partner) won the bid and named " + suitWord(trump_) +
                   " trumps. Pass them " + std::to_string(passCount()) +
                   " cards: click them, then press the button. Good cards to pass: trumps (they may complete a "
                   "run) and Aces.";
        case kReturning:
            return "Your partner passed you " + std::to_string(passCount()) + " cards. Now pass " +
                   std::to_string(passCount()) +
                   " back: cards that are not part of your meld and that you don't need, such as short suits "
                   "without Aces. Keep your trumps.";
        default: break;
        }
        const int team = seat % 2;
        std::string t = std::string(suitName(trump_)) + " are trumps. " + seatName(declarer_) + " bid " +
                        std::to_string(highBid_) + ". ";
        if (team == declarer_ % 2) {
            const int need = highBid_ - sideMeld(team) - points_[team];
            t += need > 0 ? "Your side still needs " + std::to_string(need) + " points from tricks. "
                          : "Your side has made its bid. ";
        } else {
            t += "Your side has " + std::to_string(points_[team]) + " points in tricks: stop the bidders reaching "
                 "their bid. ";
        }
        if (mayThrowIn(seat))
            t += "If you can't reach the bid even with every trick, you may throw in the hand: you lose the bid "
                 "and the others score only their meld. ";
        if (!trick_.empty()) {
            t += "You must follow suit and beat the winning card if you can";
            t += higherRequired() ? "; with none of the suit led you must trump (and beat a trump already played). "
                                  : "; with none of the suit led you must trump. ";
            const Play w = trick_[static_cast<size_t>(tricks::winningIndex(trick_, rules()))];
            if (w.first == partner)
                t += "Your partner is winning: if you may, give them a counter (Ace, 10 or King) for points. ";
        }
        return t + playHelp(seat, legalPlays(seat), rules(), partner, +1);
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        switch (phase_) {
        case kBidding: return {kBid, seat, {chooseBid(seat, level, rng)}};
        case kNaming: return {kTrump, seat, {bestTrump(seat)}};
        case kPassing:
        case kReturning: return {kGive, seat, chooseGive(seat, level)};
        case kPlaying: {
            if (mayThrowIn(seat) && level >= 2) {
                const int team = seat % 2;
                if (highBid_ - sideMeld(team) > 200) return {kThrowIn, seat, {}};
            }
            auto legal = legalPlays(seat);
            std::sort(legal.begin(), legal.end());
            legal.erase(std::unique(legal.begin(), legal.end()), legal.end());
            if (level >= 3 && legal.size() > 1) {
                std::vector<Action> cands;
                for (Card c : legal) cands.push_back({kPlay, seat, {c}});
                return searchBest(seat, cands, std::max(6, 72 / static_cast<int>(legal.size())), rng);
            }
            return {kPlay, seat, {heuristicPlay(seat, level, rng)}};
        }
        case kOver: break;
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
            std::string l = s % 2 == 0 ? "Side A" : "Side B";
            if (phase_ == kBidding) {
                if (passed_[s]) l += "  passed";
                else if (bids_[s] > 0) l += "  bid " + std::to_string(bids_[s]);
            } else if (s == declarer_) {
                l += "  bid " + std::to_string(highBid_);
            }
            if (melded_) l += "  meld " + std::to_string(meld_[s].points);
            if (s == dealer_) l += "  (dealer)";
            line2[static_cast<size_t>(s)] = l;
        }
        addTable(sc, viewer, 4, counts, line2, waitingOn());
        if (!trick_.empty()) addCentre(sc, viewer, 4, trick_, -1);
        else if (!lastTrick_.empty()) addCentre(sc, viewer, 4, lastTrick_, lastWinner_);
        if (melded_ && tricksDone_ == 0 && phase_ == kPlaying) addMelds(sc, viewer);

        const bool myTurn = seated && viewer == turn_ && phase_ != kOver;
        if (seated) {
            const auto shown = shownHand(viewer);
            std::function<bool(Card)> playable;
            if (phase_ == kPlaying && myTurn) {
                const auto legal = legalPlays(viewer);
                playable = [legal](Card c) { return hasCard(legal, c); };
            }
            const bool giving = myTurn && (phase_ == kPassing || phase_ == kReturning);
            sc.zones.push_back(handZone(shown, playable, giving ? sel : std::vector<Pick>{}));
        }

        switch (phase_) {
        case kBidding:
            if (myTurn) {
                const int b = chosenBid(sel);
                sc.prompt = (highBidder_ < 0 ? std::string("No bids yet. ")
                                             : "Highest bid " + std::to_string(highBid_) + " (" + seatName(highBidder_) +
                                                   "). ") +
                            "Your bid: " + std::to_string(b) + (mayPass(viewer) ? ", or pass." : " (you must bid).");
                sc.buttons.push_back({kBtnPass, "Pass", mayPass(viewer)});
                sc.buttons.push_back({kBtnDown, "-10", b - 10 >= minBidNow()});
                sc.buttons.push_back({kBtnUp, "+10", b + 10 <= kMaxBid});
                sc.buttons.push_back({kBtnUp50, "+50", b + 50 <= kMaxBid});
                sc.buttons.push_back({kBtnBid, "Bid " + std::to_string(b)});
            } else {
                sc.prompt = "Waiting for " + seatName(turn_) + " to bid.";
            }
            break;
        case kNaming:
            if (myTurn) {
                sc.prompt = "You won the bid at " + std::to_string(highBid_) + ": name trumps.";
                for (int s = 0; s < 4; ++s) sc.buttons.push_back({kBtnSuit + s, suitName(s)});
            } else {
                sc.prompt = "Waiting for " + seatName(turn_) + " to name trumps.";
            }
            break;
        case kPassing:
        case kReturning:
            if (myTurn) {
                const int to = (viewer + 2) % 4;
                sc.prompt = "Choose " + std::to_string(passCount()) + " cards to pass to " + seatName(to) + ".";
                sc.buttons.push_back({kBtnGive, "Pass " + std::to_string(passCount()) + " cards",
                                      static_cast<int>(sel.size()) == passCount()});
            } else {
                sc.prompt = seatName(turn_) + " is choosing cards to pass to " + seatName((turn_ + 2) % 4) + ".";
            }
            break;
        case kPlaying:
            if (myTurn) {
                if (mayThrowIn(viewer)) {
                    sc.prompt = "Your lead, or throw in the hand.";
                    sc.buttons.push_back({kBtnThrow, "Throw in"});
                } else {
                    sc.prompt = trick_.empty() ? "Your lead." : "Your turn: follow suit and beat the winning card if you can.";
                }
            } else {
                sc.prompt = "Waiting for " + seatName(turn_) + ".";
            }
            break;
        case kOver: sc.prompt = resultText(); break;
        }

        sc.sidebar.push_back("Hand " + std::to_string(handNo_) + "   game to " + std::to_string(target()));
        sc.sidebar.push_back("Dealer: " + seatName(dealer_));
        if (trump_ >= 0) sc.sidebar.push_back("Trumps: " + std::string(suitName(trump_)));
        if (declarer_ >= 0) sc.sidebar.push_back("Bid: " + std::to_string(highBid_) + " by " + seatName(declarer_));
        else if (highBidder_ >= 0) sc.sidebar.push_back("High bid: " + std::to_string(highBid_) + " (" + seatName(highBidder_) + ")");
        else sc.sidebar.push_back("Bidding: no bids yet");
        sc.sidebar.push_back("");
        for (int t = 0; t < 2; ++t) {
            sc.sidebar.push_back(std::string(t == 0 ? "Side A: " : "Side B: ") + tricks::pairName(*this, t, t + 2));
            // The score so far, then what this hand adds when it is scored.
            std::string l = "   " + countOf(scores_[t], "point");
            if (scored_) l += " (last hand " + std::string(lastGain_[t] >= 0 ? "+" : "") + std::to_string(lastGain_[t]) + ")";
            else if (melded_) l += "; this hand: meld " + std::to_string(sideMeld(t)) + ", tricks " + std::to_string(points_[t]);
            sc.sidebar.push_back(l);
        }
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer != turn_ || phase_ == kOver) return r;
        const auto shown = shownHand(viewer);
        Action a;
        if (p.kind == Pick::CardPick && p.zone == kZoneHand) {
            if (p.index < 0 || p.index >= static_cast<int>(shown.size())) return r;
            if (phase_ == kPassing || phase_ == kReturning) {
                toggle(sel, p, static_cast<size_t>(passCount()));
                return r;
            }
            if (phase_ != kPlaying) return r;
            a = {kPlay, viewer, {shown[static_cast<size_t>(p.index)]}};
        } else if (p.kind == Pick::ButtonPick) {
            const int b = chosenBid(sel);
            auto setBid = [&](int v) {
                sel.clear();
                sel.push_back({Pick::ButtonPick, kBidMark, std::clamp(v, minBidNow(), kMaxBid), kBidMark});
            };
            switch (p.button) {
            case kBtnPass: a = {kBid, viewer, {0}}; break;
            case kBtnDown: setBid(b - 10); return r;
            case kBtnUp: setBid(b + 10); return r;
            case kBtnUp50: setBid(b + 50); return r;
            case kBtnBid: a = {kBid, viewer, {b}}; break;
            case kBtnGive: a = {kGive, viewer, selectedCards(sel, kZoneHand, shown)}; break;
            case kBtnThrow: a = {kThrowIn, viewer, {}}; break;
            default:
                if (p.button >= kBtnSuit && p.button < kBtnSuit + 4) a = {kTrump, viewer, {p.button - kBtnSuit}};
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
        auto& hand = hands_[static_cast<size_t>(a.seat)];
        switch (a.type) {
        case kBid:
            if (a.args[0] == 0) {
                passed_[a.seat] = true;
                note(seatName(a.seat) + " passes.");
            } else {
                bids_[a.seat] = highBid_ = a.args[0];
                highBidder_ = a.seat;
                note(seatName(a.seat) + " bids " + std::to_string(a.args[0]) + ".");
            }
            afterBid();
            return;
        case kTrump:
            trump_ = a.args[0];
            note(seatName(a.seat) + " names " + suitWord(trump_) + " as trumps.");
            if (passCount() > 0) {
                phase_ = kPassing;
                turn_ = (declarer_ + 2) % 4;
            } else {
                meldAll();
            }
            return;
        case kGive: {
            const int to = (a.seat + 2) % 4;
            removeCards(hand, a.args);
            for (Card c : a.args) hands_[static_cast<size_t>(to)].push_back(c);
            for (Card c : a.args) {
                // The giver knows where these cards are now; the taker no longer
                // knows anything it gave the other way that came back.
                ++known(a.seat, to, c);
                for (int v = 0; v < 4; ++v)
                    if (known(v, a.seat, c) > 0) --known(v, a.seat, c);
            }
            note(seatName(a.seat) + " passes " + std::to_string(a.args.size()) + " cards to " + seatName(to) + ".");
            note("You passed " + listCards(a.args) + ".", a.seat);
            note(seatName(a.seat) + " passed you " + listCards(a.args) + ".", to);
            if (phase_ == kPassing) {
                phase_ = kReturning;
                turn_ = declarer_;
            } else {
                meldAll();
            }
            return;
        }
        case kThrowIn:
            note(seatName(a.seat) + " throws in the hand.");
            endHand(true);
            return;
        case kPlay: {
            const Card c = a.args[0];
            removeCards(hand, {c});
            for (int v = 0; v < 4; ++v)
                if (known(v, a.seat, c) > 0) --known(v, a.seat, c);
            note(seatName(a.seat) + " plays the " + cardName(c) + ".");
            if (!trick_.empty()) {
                const int led = suitOf(trick_.front().second);
                noteFollow(a.seat, c, rules());
                if (suitOf(c) != led && suitOf(c) != trump_) voids_[static_cast<size_t>(a.seat)] |= 1 << trump_;
            }
            trick_.push_back({a.seat, c});
            if (trick_.size() < 4) {
                turn_ = (turn_ + 1) % 4;
                return;
            }
            const int w = tricks::winner(trick_, rules());
            int pts = 0;
            for (const Play& p : trick_) {
                pts += counter(p.second);
                ++playedN_[static_cast<size_t>(p.second)];
                played_ |= tricks::bit(p.second);
            }
            ++tricksDone_;
            if (tricksDone_ == 12) pts += 10;
            points_[w % 2] += pts;
            ++gameTricks_[static_cast<size_t>(w)];
            note(seatName(w) + " wins the trick" + (pts ? " (" + std::to_string(pts) + " points)." : "."));
            lastTrick_ = trick_;
            lastWinner_ = w;
            trick_.clear();
            turn_ = w;
            if (tricksDone_ == 12) endHand(false);
            return;
        }
        }
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // Other hands are unknown, except meld shown on the table and cards
        // this seat passed (as long as they may still be there).
        std::vector<std::vector<Card*>> slots(4);
        for (int s = 0; s < 4; ++s) {
            if (s == seat) continue;
            int left[52];
            for (Card c = 0; c < 52; ++c) left[c] = seat >= 0 ? known(seat, s, c) : 0;
            for (Card& c : hands_[static_cast<size_t>(s)]) {
                if (c >= 0 && c < 52 && left[c] > 0) {
                    --left[c];
                    continue;
                }
                slots[static_cast<size_t>(s)].push_back(&c);
            }
        }
        shuffleHidden(slots, rules(), rng);
    }

    Action normalAction(int seat, tabletop::Rng& rng) const override {
        if (phase_ == kPlaying) return {kPlay, seat, {heuristicPlay(seat, 2, rng)}};
        return aiAction(seat, 2, rng);
    }
    long long handValue(int seat) const override { return lastGain_[seat % 2] - lastGain_[1 - seat % 2]; }

private:
    int scores_[2] = {0, 0}, points_[2] = {0, 0}, lastGain_[2] = {0, 0};
    int bids_[4] = {0, 0, 0, 0};
    bool passed_[4] = {false, false, false, false};
    int highBid_ = 0, highBidder_ = -1, declarer_ = -1, trump_ = -1;
    int dealer_ = 0, handNo_ = 0, tricksDone_ = 0, lastDeclSide_ = -1;
    bool melded_ = false;
    bool scored_ = false; // the screen only: this hand is in scores_ already
    Meld meld_[4];
    std::array<unsigned char, 52> playedN_{};
    // known_[viewer][holder][card]: copies `viewer` knows are in `holder`'s hand.
    std::vector<unsigned char> known_ = std::vector<unsigned char>(4 * 4 * 52, 0);
    Phase phase_ = kBidding;

    unsigned char& known(int v, int h, Card c) { return known_[static_cast<size_t>((v * 4 + h) * 52 + c)]; }
    unsigned char known(int v, int h, Card c) const { return known_[static_cast<size_t>((v * 4 + h) * 52 + c)]; }

    int target() const {
        static const int v[] = {1500, 1000, 500};
        return v[std::clamp(setup_.opt(kOptTarget), 0, 2)];
    }
    int minBid() const { return setup_.opt(kOptMinBid) == 1 ? 200 : 250; }
    int passCount() const {
        static const int v[] = {4, 3, 0};
        return v[std::clamp(setup_.opt(kOptPass), 0, 2)];
    }
    bool higherRequired() const { return setup_.opt(kOptHigher) == 0; }
    bool extraMarriages() const { return setup_.opt(kOptRunExtra) == 0; }
    bool dealerStuck() const { return setup_.opt(kOptAllPass) == 0; }
    tricks::TrickRules rules() const { return rulesFor(trump_); }

    int minBidNow() const { return highBidder_ < 0 ? minBid() : highBid_ + 10; }
    int passedCount() const { return passed_[0] + passed_[1] + passed_[2] + passed_[3]; }
    bool mayPass(int seat) const {
        (void)seat;
        // The last player in with no bid made is stuck with it (when the option says so).
        return !(dealerStuck() && highBidder_ < 0 && passedCount() == 3);
    }
    bool mayThrowIn(int seat) const {
        return phase_ == kPlaying && seat == declarer_ && tricksDone_ == 0 && trick_.empty();
    }
    int sideMeld(int t) const { return melded_ ? meld_[t].points + meld_[t + 2].points : 0; }
    int sideDix(int t) const { return melded_ ? meld_[t].dix + meld_[t + 2].dix : 0; }

    int chosenBid(const std::vector<Pick>& sel) const {
        for (const Pick& p : sel)
            if (p.kind == Pick::ButtonPick && p.zone == kBidMark) return std::clamp(p.index, minBidNow(), kMaxBid);
        return minBidNow();
    }

    int winningSide() const {
        if (scores_[0] >= target() && scores_[1] >= target() && lastDeclSide_ >= 0) return lastDeclSide_;
        return scores_[1] > scores_[0] ? 1 : 0;
    }

    std::vector<Card> shownHand(int seat) const {
        auto h = hands_[static_cast<size_t>(seat)];
        static const int order[4] = {0, 1, 3, 2}; // clubs, diamonds, spades, hearts
        std::stable_sort(h.begin(), h.end(), [&](Card a, Card b) {
            auto key = [&](Card c) {
                int pos = order[suitOf(c) & 3];
                if (suitOf(c) == trump_) pos = 10;
                return pos * 10 + pinPower(c, trump_);
            };
            return key(a) < key(b);
        });
        return h;
    }

    void addMelds(Scene& sc, int viewer) const {
        const int view = viewer < 0 ? 0 : viewer;
        for (int s = 0; s < 4; ++s) {
            if (meld_[s].cards.empty()) continue;
            const SeatPlace sp = seatPlace(s, view, 4);
            Zone z;
            z.id = kZoneMeld + s;
            z.lay = Lay::Fan;
            z.scale = 0.5f;
            z.label = "Meld " + std::to_string(meld_[s].points);
            for (Card c : meld_[s].cards) z.cards.push_back(SceneCard{c, true});
            if (sp.side == 0) {
                z.w = 300;
                const Rect r = zoneRect(z);
                z.x = kScreenW / 2 - r.w / 2;
                z.y = 465;
            } else {
                z.w = 170;
                const Rect r = zoneRect(z);
                z.x = sp.x - r.w / 2;
                z.y = sp.y + 62;
            }
            sc.zones.push_back(z);
        }
    }

    void startHand() {
        ++handNo_;
        dealer_ = (dealer_ + 1) % 4;
        std::vector<Card> deck = pinochleDeck();
        rng_.shuffle(deck);
        hands_.assign(4, {});
        // Dealt three at a time, starting on the dealer's left.
        for (size_t i = 0; i < deck.size(); ++i)
            hands_[(static_cast<size_t>(dealer_) + 1 + i / 3) % 4].push_back(deck[i]);
        trick_.clear();
        lastTrick_.clear();
        lastWinner_ = -1;
        played_ = 0;
        playedN_.fill(0);
        voids_.assign(4, 0);
        std::fill(known_.begin(), known_.end(), 0);
        for (int s = 0; s < 4; ++s) {
            bids_[s] = 0;
            passed_[s] = false;
            meld_[s] = Meld{};
        }
        points_[0] = points_[1] = 0;
        highBid_ = 0;
        highBidder_ = declarer_ = trump_ = -1;
        tricksDone_ = 0;
        melded_ = false;
        scored_ = false;
        phase_ = kBidding;
        turn_ = (dealer_ + 1) % 4;
        note("Hand " + std::to_string(handNo_) + ": " + seatName(dealer_) + " deals.");
    }

    void afterBid() {
        const int n = passedCount();
        if (n == 4) {
            note("Everyone passed: the cards are dealt again.");
            ++handsDone_;
            lastGain_[0] = lastGain_[1] = 0;
            startHand();
            return;
        }
        if (n == 3 && highBidder_ >= 0) {
            declarer_ = highBidder_;
            note(seatName(declarer_) + " wins the auction at " + std::to_string(highBid_) + ".");
            phase_ = kNaming;
            turn_ = declarer_;
            return;
        }
        do turn_ = (turn_ + 1) % 4;
        while (passed_[turn_]);
    }

    void meldAll() {
        melded_ = true;
        for (int s = 0; s < 4; ++s) {
            meld_[s] = computeMeld(hands_[static_cast<size_t>(s)], trump_, extraMarriages());
            // Everyone has seen the meld laid out.
            int cnt[52] = {};
            for (Card c : meld_[s].cards) ++cnt[c];
            for (int v = 0; v < 4; ++v)
                if (v != s)
                    for (Card c = 0; c < 52; ++c) known(v, s, c) = static_cast<unsigned char>(std::max<int>(known(v, s, c), cnt[c]));
            std::string text = seatName(s) + " melds ";
            if (meld_[s].parts.empty()) text += "nothing.";
            else {
                for (size_t i = 0; i < meld_[s].parts.size(); ++i)
                    text += (i ? ", " : "") + meld_[s].parts[i];
                text += ": " + std::to_string(meld_[s].points) + ".";
            }
            note(text);
        }
        phase_ = kPlaying;
        turn_ = declarer_;
        const int t = declarer_ % 2;
        if (sideMeld(t) + kTrickPoints < highBid_) {
            note(tricks::pairName(*this, t, t + 2) + " cannot reach " + std::to_string(highBid_) +
                 " even with every trick.");
            endHand(true);
        }
    }

    std::vector<Card> legalPlays(int seat) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        if (trick_.empty()) return hand;
        const auto r = rules();
        const int led = suitOf(trick_.front().second);
        const Card win = trick_[static_cast<size_t>(tricks::winningIndex(trick_, r))].second;
        const bool trumped = suitOf(win) == trump_ && led != trump_;
        auto ofSuit = [&](int s) {
            std::vector<Card> v;
            for (Card c : hand)
                if (suitOf(c) == s) v.push_back(c);
            return v;
        };
        auto beating = [&](const std::vector<Card>& v) {
            std::vector<Card> b;
            for (Card c : v)
                if (pinPower(c, trump_) > pinPower(win, trump_)) b.push_back(c);
            return b.empty() ? v : b;
        };
        const auto follow = ofSuit(led);
        if (!follow.empty()) return higherRequired() && !trumped ? beating(follow) : follow;
        const auto trumps = ofSuit(trump_);
        if (!trumps.empty()) return higherRequired() && suitOf(win) == trump_ ? beating(trumps) : trumps;
        return hand;
    }

    void endHand(bool conceded) {
        ++handsDone_;
        const int dt = declarer_ % 2, ot = 1 - dt;
        int gain[2] = {0, 0};
        // The box: this heading, everyone's meld as cards, then the scoring.
        const std::string head = "End of hand " + std::to_string(handNo_) + ": " + seatName(declarer_) + " bid " +
                                 std::to_string(highBid_) + " with " + suitWord(trump_) + " as trumps.";
        std::vector<PauseRow> rows;
        if (melded_)
            for (int s = 0; s < 4; ++s) {
                PauseRow r;
                r.name = seatName(s);
                r.lit = meld_[s].cards;
                r.text = meld_[s].points ? "meld " + std::to_string(meld_[s].points) : "no meld";
                rows.push_back(r);
            }
        std::ostringstream sum;
        const std::string dn = tricks::pairName(*this, dt, dt + 2), on = tricks::pairName(*this, ot, ot + 2);
        if (conceded) {
            gain[dt] = -highBid_;
            gain[ot] = sideMeld(ot);
            sum << dn << " give up the hand: -" << highBid_ << ".\n" << on << " score their meld: " << gain[ot] << ".\n";
        } else {
            const int total = sideMeld(dt) + points_[dt];
            if (total >= highBid_) {
                gain[dt] = total;
                sum << dn << ": meld " << sideMeld(dt) << " + tricks " << points_[dt] << " = " << total
                    << ", bid made: +" << total << ".\n";
            } else {
                gain[dt] = -highBid_;
                sum << dn << ": meld " << sideMeld(dt) << " + tricks " << points_[dt] << " = " << total
                    << ", short of the bid: -" << highBid_ << ".\n";
            }
            if (points_[ot] > 0) {
                gain[ot] = sideMeld(ot) + points_[ot];
                sum << on << ": meld " << sideMeld(ot) << " + tricks " << points_[ot] << " = +" << gain[ot] << ".\n";
            } else {
                gain[ot] = sideDix(ot);
                sum << on << " took no points in tricks, so their meld is lost"
                    << (gain[ot] ? " (except the dix: +" + std::to_string(gain[ot]) + ")" : "") << ".\n";
            }
        }
        for (int t = 0; t < 2; ++t) {
            scores_[t] += gain[t];
            lastGain_[t] = gain[t];
            note(tricks::pairName(*this, t, t + 2) + (gain[t] >= 0 ? " score +" : " score ") + std::to_string(gain[t]) + ".");
        }
        lastDeclSide_ = dt;
        scored_ = true;
        sum << "\nScore: " << tricks::pairName(*this, 0, 2) << " " << scores_[0] << ", " << tricks::pairName(*this, 1, 3)
            << " " << scores_[1] << ".";
        const bool done = scores_[0] >= target() || scores_[1] >= target();
        if (done && (scores_[0] != scores_[1] || (scores_[0] >= target() && scores_[1] >= target()))) {
            phase_ = kOver;
            sum << "\n\n" << resultText();
            note(resultText());
            showPause(head, rows, sum.str());
            return;
        }
        showPause(head, rows, sum.str());
        startHand();
    }

    // With no card rows the box shows only its first text: put it all there.
    void showPause(const std::string& head, const std::vector<PauseRow>& rows, const std::string& after) {
        if (quiet_) return;
        if (rows.empty()) pause(head + "\n\n" + after);
        else pause(head, rows, after);
    }

    // ---- Computer players -----------------------------------------------------

    // Rough trick points a side takes with this hand and `trump` as trumps.
    static int trickEstimate(const std::vector<Card>& hand, int trump) {
        int aces = 0, len = 0, tens = 0;
        for (Card c : hand) {
            if (suitOf(c) == trump) {
                ++len;
                if (rankOf(c) == kAce) aces += 2;
            } else if (rankOf(c) == kAce) {
                aces += 2;
            } else if (rankOf(c) == 10) {
                ++tens;
            }
        }
        return std::clamp(90 + 5 * aces + 3 * tens + 15 * std::max(0, len - 4), 60, 220);
    }

    int bestTrump(int seat) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        int best = 0, bestV = -1;
        for (int s = 0; s < 4; ++s) {
            int len = 0;
            for (Card c : hand) len += suitOf(c) == s;
            const int v = computeMeld(hand, s, extraMarriages()).points + trickEstimate(hand, s) + 10 * len;
            if (v > bestV) best = s, bestV = v;
        }
        return best;
    }

    int chooseBid(int seat, int level, tabletop::Rng& rng) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        int worth = 0;
        for (int s = 0; s < 4; ++s)
            worth = std::max(worth, computeMeld(hand, s, extraMarriages()).points + trickEstimate(hand, s));
        worth += passCount() > 0 ? 50 : 30; // the partner's meld (and the cards they pass)
        if (level <= 1) worth += rng.below(81) - 40;
        else if (level >= 3) {
            // The partner's bids show strength; the opponents' passes leave more for us.
            const int partner = (seat + 2) % 4;
            if (bids_[partner] > 0) worth += 30;
        }
        const int next = minBidNow();
        if (!mayPass(seat)) return next;
        if (highBidder_ == (seat + 2) % 4 && next + 40 > worth) return 0; // let partner have it
        return next <= worth ? next : 0;
    }

    std::vector<int> chooseGive(int seat, int level) const {
        auto hand = hands_[static_cast<size_t>(seat)];
        const size_t n = static_cast<size_t>(passCount());
        std::vector<Card> give;
        if (phase_ == kPassing) {
            // To the declarer: trumps and Aces, but not the cards of our own meld outside trumps.
            const Meld mine = computeMeld(hand, trump_, extraMarriages());
            std::stable_sort(hand.begin(), hand.end(), [&](Card a, Card b) {
                auto key = [&](Card c) {
                    int k = pinPower(c, trump_);
                    if (suitOf(c) == trump_) k += 200;
                    else if (rankOf(c) == kAce) k += 100;
                    if (level >= 2 && suitOf(c) != trump_ && hasCard(mine.cards, c)) k -= 60;
                    return k;
                };
                return key(a) > key(b);
            });
            give.assign(hand.begin(), hand.begin() + static_cast<long>(n));
        } else {
            // Back to the partner: the cards whose loss costs the least meld,
            // keeping trumps and Aces.
            for (size_t k = 0; k < n; ++k) {
                size_t best = 0;
                int bestKey = 1 << 30;
                for (size_t i = 0; i < hand.size(); ++i) {
                    auto h = hand;
                    h.erase(h.begin() + static_cast<long>(i));
                    const Card c = hand[i];
                    int key = -computeMeld(h, trump_, extraMarriages()).points * 10;
                    if (suitOf(c) == trump_) key += 600;
                    if (rankOf(c) == kAce) key += 300;
                    key += pinPower(c, trump_);
                    if (key < bestKey) best = i, bestKey = key;
                }
                give.push_back(hand[best]);
                hand.erase(hand.begin() + static_cast<long>(best));
            }
        }
        return give;
    }

    Card heuristicPlay(int seat, int level, tabletop::Rng& rng) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        tricks::PlayView v;
        v.hand = &hand;
        v.legal = legalPlays(seat);
        v.trick = &trick_;
        v.rules = rules();
        v.seat = seat;
        v.partner = (seat + 2) % 4;
        v.inTrick = 4;
        // A card is unseen while a copy of it may still be in another hand.
        int left[52];
        for (Card c = 0; c < 52; ++c) left[c] = 0;
        for (Card c : pinochleDeck()) ++left[c];
        for (Card c = 0; c < 52; ++c) left[c] -= playedN_[static_cast<size_t>(c)];
        for (Card c : hand) --left[c];
        for (const Play& p : trick_) --left[p.second];
        for (Card c = 0; c < 52; ++c)
            if (left[c] > 0) v.unseen |= tricks::bit(c);
        Card pick = tricks::choosePlay(v, +1, level, rng);
        if (level >= 2 && !trick_.empty() && counter(pick) == 0) {
            // The partner has this trick: give them a counter.
            const Play w = trick_[static_cast<size_t>(tricks::winningIndex(trick_, v.rules))];
            if (w.first == v.partner && (trick_.size() == 3 || tricks::isMaster(w.second, v.unseen, v.rules))) {
                Card best = kNoCard;
                for (Card c : v.legal) {
                    if (counter(c) == 0 || tricks::wouldWin(trick_, seat, c, v.rules)) continue;
                    if (suitOf(c) == trump_ || (rankOf(c) == kAce && tricks::isMaster(c, v.unseen, v.rules))) continue;
                    if (best == kNoCard || pinPower(c, trump_) > pinPower(best, trump_)) best = c;
                }
                if (best != kNoCard) pick = best;
            }
        }
        return pick;
    }

    friend std::vector<int> partners::pinochleScores(const Match& m);
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Pinochle>(s); }

} // namespace

namespace partners {
std::unique_ptr<Match> rigPinochle(const Setup& s, const tricks::Rig& r) { return std::make_unique<Pinochle>(s, r); }
std::vector<int> pinochleScores(const Match& m) { return static_cast<const Pinochle&>(m).scoreList(); }
int pinochleMeld(const std::vector<Card>& hand, int trump, bool extraMarriages) {
    return computeMeld(hand, trump, extraMarriages).points;
}
} // namespace partners

const GameInfo& pinochleInfo() {
    static const GameInfo info{
        "pinochle",
        "Pinochle",
        "Trick-taking",
        "Partners bid, meld and take tricks with a 48-card pack.",
        4,
        4,
        4,
        false,
        {
            {"target", "Game", "The score a side needs to win.", {"1500", "1000", "500"}, 0},
            {"minbid", "Lowest bid", "The smallest opening bid.", {"250", "200"}, 0},
            {"pass", "Passing cards", "Cards the declarer's partner passes over, and the declarer passes back.",
             {"4 each way", "3 each way", "None"}, 0},
            {"higher", "Beating the winning card", "Whether you must play a card that beats the winning card when you can.",
             {"Must beat it", "Need not"}, 0},
            {"runextra", "Extra King or Queen with a run", "Whether a second King or Queen of trumps beside a run scores a marriage.",
             {"40 each", "Only as a pair"}, 0},
            {"allpass", "If everyone passes", "What happens when nobody bids.",
             {"Last player must bid", "Deal again"}, 0},
        },
        &create,
        7, // tutorialSeed: you bid first, with a run in spades
    };
    return info;
}

} // namespace ct
