// Ninety-Nine (docs/rules/ninetynine.md): David Parlett's game. Each player
// lays three of their own cards aside as a bid - clubs 3, hearts 2, spades
// 1, diamonds 0 - and tries to take exactly that many tricks. One player
// may declare (bid cards face up) or reveal (whole hand face up) for a
// premium. Trumps follow from how many made their bids last deal.
#include <algorithm>
#include <sstream>

#include "cards/table.hpp"
#include "families/classictricks/rig.hpp"
#include "families/tricks/trickmatch.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using tricks::Play;

enum Opt { kOptPremiums, kOptMatch };
enum ActType { kBidCards = 0, kPremium = 1, kPlay = 2 };
enum Phase { kBidding, kPremiums, kPlaying, kOver };
enum Premium { kNone = 0, kDeclare = 1, kReveal = 2 };
enum ButtonId { kBtnBid = 1, kBtnPass = 2, kBtnDeclare = 3, kBtnReveal = 4 };
constexpr int kZoneBids = 10; // + seat: a seat's bid cards
constexpr int kTarget = 100;

int suitValue(int suit) {
    switch (suit) {
    case kClubs: return 3;
    case kHearts: return 2;
    case kSpades: return 1;
    default: return 0;
    }
}
int bidOf(const std::vector<Card>& cs) {
    int b = 0;
    for (Card c : cs) b += suitValue(suitOf(c));
    return b;
}

class NinetyNine : public tricks::TrickMatch {
public:
    explicit NinetyNine(const Setup& s) : TrickMatch(s) {
        init();
        dealer_ = rng_.below(seats());
        startDeal();
    }

    // Tests: a deal set by hand (r.trump for this deal).
    NinetyNine(const Setup& s, const classic::Rig& r) : TrickMatch(s) {
        init();
        dealer_ = (r.dealer + seats() - 1) % seats();
        if (r.scores.size() == static_cast<size_t>(seats())) scores_ = r.scores;
        startDeal();
        hands_ = r.hands;
        trump_ = r.trump;
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<NinetyNine>(*this); }
    const std::vector<int>& scoreList() const { return scores_; }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        std::vector<int> w;
        if (phase_ == kBidding) {
            for (int s = 0; s < seats(); ++s)
                if (bidCards_[static_cast<size_t>(s)].empty()) w.push_back(s);
        } else if (phase_ != kOver) {
            w.push_back(turn_);
        }
        return w;
    }

    bool isLegal(const Action& a) const override {
        if (a.seat < 0 || a.seat >= seats()) return false;
        switch (a.type) {
        case kBidCards: {
            if (phase_ != kBidding || !bidCards_[static_cast<size_t>(a.seat)].empty() || a.args.size() != 3) return false;
            const std::vector<Card> c(a.args.begin(), a.args.end());
            if (c[0] == c[1] || c[0] == c[2] || c[1] == c[2]) return false;
            return hasAll(hands_[static_cast<size_t>(a.seat)], c);
        }
        case kPremium:
            return phase_ == kPremiums && a.seat == turn_ && a.args.size() == 1 && premiumAllowed(a.args[0]);
        case kPlay:
            return phase_ == kPlaying && a.seat == turn_ && a.args.size() == 1 &&
                   hasCard(legalPlays(a.seat), a.args[0]);
        }
        return false;
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (seat < 0 || seat >= seats()) return v;
        if (phase_ == kBidding && bidCards_[static_cast<size_t>(seat)].empty()) {
            const auto& h = hands_[static_cast<size_t>(seat)];
            for (size_t i = 0; i < h.size(); ++i)
                for (size_t j = i + 1; j < h.size(); ++j)
                    for (size_t k = j + 1; k < h.size(); ++k) v.push_back({kBidCards, seat, {h[i], h[j], h[k]}});
        } else if (phase_ == kPremiums && seat == turn_) {
            for (int p = kNone; p <= kReveal; ++p)
                if (premiumAllowed(p)) v.push_back({kPremium, seat, {p}});
        } else if (phase_ == kPlaying && seat == turn_) {
            for (Card c : legalPlays(seat)) v.push_back({kPlay, seat, {c}});
        }
        return v;
    }

    std::vector<int> standings() const override {
        const auto& sc = rubber() ? totals_ : scores_;
        std::vector<int> order(static_cast<size_t>(seats()));
        for (int s = 0; s < seats(); ++s) order[static_cast<size_t>(s)] = s;
        std::stable_sort(order.begin(), order.end(),
                         [&](int a, int b) { return sc[static_cast<size_t>(a)] > sc[static_cast<size_t>(b)]; });
        return order;
    }

    std::string resultText() const override {
        const auto& sc = rubber() ? totals_ : scores_;
        const auto st = standings();
        const int top = sc[static_cast<size_t>(st[0])];
        std::vector<int> tied;
        for (int s : st)
            if (sc[static_cast<size_t>(s)] == top) tied.push_back(s);
        const std::string what = rubber() ? " the rubber" : "";
        if (tied.size() > 1) {
            std::string names;
            for (size_t i = 0; i < tied.size(); ++i) names += (i ? (i + 1 == tied.size() ? " and " : ", ") : "") + seatName(tied[i]);
            return names + " tie for" + (rubber() ? " the rubber" : " first") + " with " + std::to_string(top) + " points!";
        }
        return seatName(st[0]) + " wins" + what + " with " + std::to_string(top) + " points!";
    }

    std::string resultScore(int seat) const override {
        return countOf((rubber() ? totals_ : scores_)[static_cast<size_t>(seat)], "point");
    }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int v = std::max(0, viewer);
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Ninety-Nine. Each deal you bid how many tricks you will take - not by saying a "
                     "number, but by laying three of your own cards aside. You score a point for every trick, and "
                     "a big bonus for taking exactly your bid. The first to " + std::to_string(kTarget) +
                         " points wins.",
                     kPointNothing});
        t.push_back({"These are your " + std::to_string(hands_[static_cast<size_t>(v)].size()) +
                         " cards. Choose three of them for your bid: each club counts 3 tricks, each heart 2, each "
                         "spade 1 and each diamond 0. Three spades bid 3, a club and two diamonds bid 3 too. The "
                         "other " + std::to_string(tricksInDeal()) + " cards are played to tricks.",
                     kZoneHand});
        t.push_back({"The other players. Their bid cards lie face down beside the table until the end of the deal.",
                     kZoneOpponent + (v + 1) % seats()});
        t.push_back({"A trick: the leader plays any card, then each player in turn plays one. You must play the suit "
                     "led if you can; if you can't, any card will do. The highest trump wins, or the highest card "
                     "of the suit led. The first deal has no trumps; after that, trumps depend on how many players "
                     "made their bids.",
                     kPointNothing});
        t.push_back({"Scoring: 1 point per trick. Taking exactly your bid adds " + bonusText() +
                         (premiumsOn() ? " Before play, one player may declare (show their bid cards) for 30 more, "
                                         "or reveal (show their whole hand too) for 60 - but if they fail, everyone "
                                         "else scores it."
                                       : ""),
                     kPointNothing});
        t.push_back({"Scores, tricks and known bids are on the name plates.", kPointTags});
        t.push_back({"The trumps, the deal and the scores are here.", kPointSidebar});
        t.push_back({"Every move is written here.", kPointLog});
        t.push_back({"This line says what to do now. Click three cards, then press Bid.", kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        const std::string trumpText = trump_ >= 0 ? std::string(suitName(trump_)) + " are trumps this deal. "
                                                  : "There are no trumps this deal. ";
        if (phase_ == kBidding) {
            if (!bidCards_[static_cast<size_t>(seat)].empty()) return "Waiting for the others to choose their bid cards.";
            return trumpText + "Choose three cards to lay aside as your bid: clubs count 3, hearts 2, spades 1, "
                               "diamonds 0. First guess how many tricks the other " +
                   std::to_string(tricksInDeal()) +
                   " cards will take (Aces, Kings with company, and long trumps), then find three cards that add up "
                   "to that number - ideally cards you don't need for tricks. Click three cards, then press Bid.";
        }
        if (seat != turn_) return "Waiting for " + seatName(turn_) + ".";
        const int b = bidOf(bidCards_[static_cast<size_t>(seat)]);
        if (phase_ == kPremiums) {
            std::string t = "You bid " + std::to_string(b) + ". ";
            if (premium_ == kDeclare) t += seatName(premiumSeat_) + " has declared: you may only reveal now, or pass. ";
            return t + "Declare to show your bid cards and win 30 more if you make it; reveal to show your whole hand "
                       "too, for 60. If you fail, each other player scores the premium instead. Only do it when "
                       "your hand will surely take exactly your bid. Otherwise pass.";
        }
        const int w = won_[static_cast<size_t>(seat)];
        std::string t = trumpText + "You bid " + std::to_string(b) + " and have taken " + std::to_string(w) + ". ";
        const int want = wantTricks(seat);
        t += want > 0 ? "You need more tricks. " : "You have enough: try to lose the rest. ";
        return t + playHelp(seat, legalPlays(seat), rules(), -1, want);
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        switch (phase_) {
        case kBidding: {
            if (level >= 3) {
                std::vector<Action> cands;
                for (const auto& c : bestBids(seat, 4)) cands.push_back({kBidCards, seat, c});
                return searchBest(seat, cands, 6, rng);
            }
            return {kBidCards, seat, chooseBid(seat, level, rng)};
        }
        case kPremiums:
            if (level >= 3) {
                // Search only when the hand looks safe enough to consider it.
                const int p = choosePremium(seat, 2, rng);
                if (p == kNone) return {kPremium, seat, {kNone}};
                std::vector<Action> cands;
                for (int x = kNone; x <= kReveal; ++x)
                    if (premiumAllowed(x)) cands.push_back({kPremium, seat, {x}});
                return searchBest(seat, cands, 16, rng);
            }
            return {kPremium, seat, {choosePremium(seat, level, rng)}};
        case kPlaying: {
            const auto legal = legalPlays(seat);
            if (level >= 3 && legal.size() > 1) {
                std::vector<Action> cands;
                for (Card c : legal) cands.push_back({kPlay, seat, {c}});
                return searchBest(seat, cands, std::max(6, 48 / static_cast<int>(legal.size())), rng);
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
        const int n = seats();
        const bool seated = viewer >= 0 && viewer < n;
        std::vector<int> counts(static_cast<size_t>(n));
        std::vector<std::string> line2(static_cast<size_t>(n));
        for (int s = 0; s < n; ++s) {
            counts[static_cast<size_t>(s)] = static_cast<int>(hands_[static_cast<size_t>(s)].size());
            std::string l = "Score " + std::to_string(scores_[static_cast<size_t>(s)]);
            if (phase_ == kPlaying) l += "  tricks " + std::to_string(won_[static_cast<size_t>(s)]);
            if (bidShown(s, viewer)) l += "  bid " + std::to_string(bidOf(bidCards_[static_cast<size_t>(s)]));
            if (s == premiumSeat_) l += premium_ == kReveal ? "  (revealed)" : "  (declared)";
            if (s == dealer_) l += "  (dealer)";
            line2[static_cast<size_t>(s)] = l;
        }
        addTable(sc, viewer, n, counts, line2, waitingOn());
        // A revealed hand lies face up for everyone.
        if (premium_ == kReveal && phase_ == kPlaying)
            for (Zone& z : sc.zones)
                if (z.id == kZoneOpponent + premiumSeat_) {
                    z.cards.clear();
                    for (Card c : sortedHand(hands_[static_cast<size_t>(premiumSeat_)])) z.cards.push_back(SceneCard{c, true});
                    z.label = "Revealed";
                }
        if (!trick_.empty()) addCentre(sc, viewer, n, trick_, -1);
        else if (!lastTrick_.empty()) addCentre(sc, viewer, n, lastTrick_, lastWinner_);
        const auto waiting = waitingOn();
        const bool myTurn = seated && std::find(waiting.begin(), waiting.end(), viewer) != waiting.end();
        if (seated) {
            const auto shown = sortedHand(hands_[static_cast<size_t>(viewer)]);
            std::function<bool(Card)> playable;
            if (phase_ == kPlaying && myTurn) {
                const auto legal = legalPlays(viewer);
                playable = [legal](Card c) { return hasCard(legal, c); };
            }
            sc.zones.push_back(handZone(shown, playable, phase_ == kBidding && myTurn ? sel : std::vector<Pick>{}));
        }
        addBids(sc, viewer);
        switch (phase_) {
        case kBidding:
            if (myTurn) {
                const auto shown = sortedHand(hands_[static_cast<size_t>(viewer)]);
                const auto chosen = selectedCards(sel, kZoneHand, shown);
                sc.prompt = chosen.size() == 3 ? "Bid " + std::to_string(bidOf(chosen)) + " with these three cards?"
                                               : "Choose three cards for your bid (clubs 3, hearts 2, spades 1, diamonds 0).";
                sc.buttons.push_back({kBtnBid, chosen.size() == 3 ? "Bid " + std::to_string(bidOf(chosen)) : "Bid",
                                      chosen.size() == 3});
            } else {
                sc.prompt = "Waiting for the others to choose their bids.";
            }
            break;
        case kPremiums:
            if (myTurn) {
                sc.prompt = "Declare or reveal for a premium, or pass.";
                sc.buttons.push_back({kBtnPass, "Pass"});
                if (premiumAllowed(kDeclare)) sc.buttons.push_back({kBtnDeclare, "Declare (30)"});
                if (premiumAllowed(kReveal)) sc.buttons.push_back({kBtnReveal, "Reveal (60)"});
            } else {
                sc.prompt = "Waiting for " + seatName(turn_) + " to declare or pass.";
            }
            break;
        case kPlaying:
            sc.prompt = myTurn ? (trick_.empty() ? "Your lead." : "Your turn: follow suit if you can.")
                               : "Waiting for " + seatName(turn_) + ".";
            break;
        case kOver: sc.prompt = resultText(); break;
        }
        sc.sidebar.push_back("Deal " + std::to_string(dealNo_) + "   game to " + std::to_string(kTarget));
        if (rubber()) sc.sidebar.push_back("Game " + std::to_string(gameNo_) + " of " + std::to_string(rubberGames()));
        sc.sidebar.push_back("Trumps: " + std::string(trump_ >= 0 ? suitName(trump_) : "none"));
        sc.sidebar.push_back("Dealer: " + seatName(dealer_));
        sc.sidebar.push_back("Bid cards: C 3, H 2, S 1, D 0");
        if (premium_ != kNone)
            sc.sidebar.push_back(seatName(premiumSeat_) + (premium_ == kReveal ? " revealed" : " declared"));
        sc.sidebar.push_back("");
        for (int s : standings()) {
            std::string l = seatName(s) + ": " + std::to_string(scores_[static_cast<size_t>(s)]);
            // At the end the last game is in the rubber total too.
            if (rubber() && phase_ == kOver) l = seatName(s) + ": rubber total " + std::to_string(totals_[static_cast<size_t>(s)]);
            else if (rubber()) l += ", earlier games " + std::to_string(totals_[static_cast<size_t>(s)]);
            sc.sidebar.push_back(l);
        }
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer < 0 || viewer >= seats()) return r;
        const auto shown = sortedHand(hands_[static_cast<size_t>(viewer)]);
        auto act = [&](const Action& a) {
            if (isLegal(a)) {
                r.act = true;
                r.action = a;
                sel.clear();
            }
        };
        if (p.kind == Pick::CardPick && p.zone == kZoneHand && p.index >= 0 && p.index < static_cast<int>(shown.size())) {
            if (phase_ == kBidding && bidCards_[static_cast<size_t>(viewer)].empty()) toggle(sel, p, 3);
            else if (phase_ == kPlaying) act({kPlay, viewer, {shown[static_cast<size_t>(p.index)]}});
        } else if (p.kind == Pick::ButtonPick) {
            if (p.button == kBtnBid) {
                const auto cards = selectedCards(sel, kZoneHand, shown);
                if (cards.size() == 3) act({kBidCards, viewer, cards});
            } else if (p.button == kBtnPass) act({kPremium, viewer, {kNone}});
            else if (p.button == kBtnDeclare) act({kPremium, viewer, {kDeclare}});
            else if (p.button == kBtnReveal) act({kPremium, viewer, {kReveal}});
        }
        return r;
    }

protected:
    void doApply(const Action& a) override {
        const int n = seats();
        switch (a.type) {
        case kBidCards: {
            const std::vector<Card> c(a.args.begin(), a.args.end());
            removeCards(hands_[static_cast<size_t>(a.seat)], c);
            bidCards_[static_cast<size_t>(a.seat)] = c;
            note(seatName(a.seat) + " lays three bid cards aside.");
            note("You bid " + std::to_string(bidOf(c)) + " with " + listCards(c) + ".", a.seat);
            for (const auto& b : bidCards_)
                if (b.empty()) return;
            turn_ = (dealer_ + 1) % n;
            if (premiumsOn()) {
                phase_ = kPremiums;
            } else {
                phase_ = kPlaying;
            }
            return;
        }
        case kPremium: {
            const int p = a.args[0];
            if (p == kNone) {
                note(seatName(a.seat) + " passes.");
            } else {
                if (premium_ == kDeclare) note(seatName(a.seat) + " reveals, over " + seatName(premiumSeat_) + "'s declaration!");
                premium_ = p;
                premiumSeat_ = a.seat;
                const std::string bid = std::to_string(bidOf(bidCards_[static_cast<size_t>(a.seat)]));
                note(seatName(a.seat) + (p == kReveal ? " reveals" : " declares") + " a bid of " + bid + " (" +
                     listCards(bidCards_[static_cast<size_t>(a.seat)]) + ")" +
                     (p == kReveal ? " and lays their hand face up." : "."));
            }
            if (a.seat == dealer_ || premium_ == kReveal) {
                phase_ = kPlaying;
                turn_ = (dealer_ + 1) % n;
            } else {
                turn_ = (turn_ + 1) % n;
            }
            return;
        }
        case kPlay: break;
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
        ++won_[static_cast<size_t>(w)];
        ++gameTricks_[static_cast<size_t>(w)];
        note(seatName(w) + " wins the trick.");
        for (const Play& p : trick_) played_ |= tricks::bit(p.second);
        lastTrick_ = trick_;
        lastWinner_ = w;
        trick_.clear();
        turn_ = w;
        if (hands_[static_cast<size_t>(w)].empty()) endDeal();
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // Other hands and bid cards are unknown, unless declared or revealed.
        const int n = seats();
        std::vector<std::vector<Card*>> slots(static_cast<size_t>(2 * n));
        for (int s = 0; s < n; ++s) {
            if (s == seat) continue;
            if (!(premium_ == kReveal && s == premiumSeat_ && phase_ == kPlaying))
                for (Card& c : hands_[static_cast<size_t>(s)]) slots[static_cast<size_t>(s)].push_back(&c);
            if (!bidShown(s, seat))
                for (Card& c : bidCards_[static_cast<size_t>(s)]) slots[static_cast<size_t>(n + s)].push_back(&c);
        }
        shuffleHidden(slots, rules(), rng);
    }

    Action normalAction(int seat, tabletop::Rng& rng) const override {
        switch (phase_) {
        case kBidding: return {kBidCards, seat, chooseBid(seat, 2, rng)};
        case kPremiums: return {kPremium, seat, {choosePremium(seat, 2, rng)}};
        default: return {kPlay, seat, {heuristicPlay(seat, 2, rng)}};
        }
    }
    long long handValue(int seat) const override {
        long long mine = 0, others = 0;
        for (int s = 0; s < seats(); ++s) (s == seat ? mine : others) += lastGain_[static_cast<size_t>(s)];
        return mine * (seats() - 1) - others;
    }

private:
    std::vector<std::vector<Card>> bidCards_;
    std::vector<int> scores_, totals_, lastGain_, won_;
    Phase phase_ = kBidding;
    int dealer_ = 0, dealNo_ = 0, gameNo_ = 1, trump_ = -1, premium_ = kNone, premiumSeat_ = -1;

    bool premiumsOn() const { return setup_.opt(kOptPremiums) != 2; }
    bool revealOn() const { return setup_.opt(kOptPremiums) == 0; }
    bool rubber() const { return setup_.opt(kOptMatch) == 1; }
    int rubberGames() const { return seats(); }
    int tricksInDeal() const { return seats() == 4 ? 10 : 9; }
    tricks::TrickRules rules() const { return tricks::TrickRules{trump_}; }

    std::string bonusText() const {
        return seats() == 4 ? "30 if you are the only one, 20 if two of you make it, 10 if three do (nothing if "
                              "all four do). With four players three diamonds bid 0 or 10."
                            : "30 if you are the only one, 20 if two of you make it, 10 if all three do.";
    }

    bool bidShown(int s, int viewer) const {
        if (s == viewer) return true;
        return s == premiumSeat_ && premium_ != kNone && phase_ != kBidding && phase_ != kOver;
    }

    // Each seat's bid cards beside its own hand: below a side seat's cards,
    // right of the top seat's, left of your own. Not at the end (the result
    // box would cover them).
    void addBids(Scene& sc, int viewer) const {
        if (phase_ == kOver) return;
        const int n = seats(), view = viewer < 0 ? 0 : viewer;
        float handX = kScreenW / 2 - 60;
        for (const Zone& z : sc.zones)
            if (z.id == kZoneHand) handX = z.x;
        for (int s = 0; s < n; ++s) {
            const auto& b = bidCards_[static_cast<size_t>(s)];
            if (b.empty()) continue;
            Zone z;
            z.id = kZoneBids + s;
            z.lay = Lay::Row;
            z.scale = 0.55f;
            const bool up = bidShown(s, viewer);
            z.label = s == viewer ? "Your bid: " + std::to_string(bidOf(b)) : up ? "Bid " + std::to_string(bidOf(b)) : "Bid cards";
            for (Card c : b) z.cards.push_back(up ? SceneCard{c, true} : SceneCard{kNoCard, false});
            const Rect r = zoneRect(z);
            const SeatPlace sp = seatPlace(s, view, n);
            if (sp.side == 0) {
                z.x = std::max(8.0f, handX - r.w - 30);
                z.y = 610;
            } else if (sp.side == 2) {
                z.x = sp.x + 100;
                z.y = sp.y - 10;
            } else {
                z.x = sp.x - r.w / 2;
                z.y = sp.y + 62;
            }
            sc.zones.push_back(z);
        }
    }

    bool premiumAllowed(int p) const {
        if (p == kNone) return true;
        if (!premiumsOn()) return false;
        if (p == kDeclare) return premium_ == kNone;
        return revealOn() && premium_ != kReveal;
    }

    void init() {
        const auto n = static_cast<size_t>(seats());
        scores_.assign(n, 0);
        totals_.assign(n, 0);
        lastGain_.assign(n, 0);
    }

    std::vector<Card> pack() const {
        std::vector<Card> deck;
        for (Card c : makeDeck())
            if (seats() == 4 || rankOf(c) >= 6) deck.push_back(c);
        return deck;
    }

    void startDeal() {
        const int n = seats();
        ++dealNo_;
        dealer_ = (dealer_ + 1) % n;
        std::vector<Card> deck = pack();
        rng_.shuffle(deck);
        hands_.assign(static_cast<size_t>(n), {});
        for (size_t i = 0; i < deck.size(); ++i) hands_[(static_cast<size_t>(dealer_) + 1 + i) % static_cast<size_t>(n)].push_back(deck[i]);
        bidCards_.assign(static_cast<size_t>(n), {});
        won_.assign(static_cast<size_t>(n), 0);
        trick_.clear();
        lastTrick_.clear();
        lastWinner_ = -1;
        played_ = 0;
        voids_.assign(static_cast<size_t>(n), 0);
        premium_ = kNone;
        premiumSeat_ = -1;
        phase_ = kBidding;
        turn_ = (dealer_ + 1) % n;
        note("Deal " + std::to_string(dealNo_) + ": " + seatName(dealer_) + " deals. " +
             (trump_ >= 0 ? std::string(suitName(trump_)) + " are trumps." : std::string("No trumps.")));
    }

    std::vector<Card> legalPlays(int seat) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        if (trick_.empty()) return hand;
        return tricks::mayFollow(hand, suitOf(trick_[0].second), rules());
    }

    bool made(int s) const {
        const auto& b = bidCards_[static_cast<size_t>(s)];
        const int w = won_[static_cast<size_t>(s)];
        const int bid = bidOf(b);
        if (seats() == 4 && b.size() == 3 && bid == 0) return w == 0 || w == 10;
        return w == bid;
    }

    void endDeal() {
        ++handsDone_;
        const int n = seats();
        int ok = 0;
        for (int s = 0; s < n; ++s) ok += made(s);
        static const int bonus3[] = {0, 30, 20, 10};
        static const int bonus4[] = {0, 30, 20, 10, 0};
        const int bonus = n == 4 ? bonus4[ok] : bonus3[ok];
        const int prem = premium_ == kReveal ? 60 : premium_ == kDeclare ? 30 : 0;
        const bool premOk = premium_ != kNone && made(premiumSeat_);
        std::ostringstream sum;
        sum << "End of deal " << dealNo_ << "\n\n";
        for (int s = 0; s < n; ++s) {
            const bool m = made(s);
            const int took = won_[static_cast<size_t>(s)];
            int g = took + (m ? bonus : 0);
            // The points, part by part: "1 trick + 20 bonus + 30 (Esme failed)".
            std::string parts = countOf(took, "trick");
            if (m && bonus) parts += " + " + std::to_string(bonus) + " bonus";
            const std::string what = premium_ == kReveal ? "revealing" : "declaring";
            if (premium_ != kNone) {
                if (s == premiumSeat_ && premOk) g += prem, parts += " + " + std::to_string(prem) + " for " + what;
                if (s != premiumSeat_ && !premOk) g += prem, parts += " + " + std::to_string(prem) + " (" + seatName(premiumSeat_) + " failed)";
            }
            lastGain_[static_cast<size_t>(s)] = g;
            scores_[static_cast<size_t>(s)] += g;
            const int bid = bidOf(bidCards_[static_cast<size_t>(s)]);
            sum << seatName(s) << ": bid " << bid << ", took " << took << (m ? " - made it" : "") << "\n   " << parts
                << " = +" << g << ", total " << scores_[static_cast<size_t>(s)] << "\n";
            note(seatName(s) + " bid " + std::to_string(bid) + " (" + listCards(bidCards_[static_cast<size_t>(s)]) +
                 ") and took " + std::to_string(won_[static_cast<size_t>(s)]) + (m ? ": made it." : "."));
        }
        if (premium_ != kNone) {
            const std::string what = premium_ == kReveal ? "revealed" : "declared";
            sum << "\n" << seatName(premiumSeat_) << " " << what << (premOk ? " and made it: " : " and failed: the others score ")
                << prem << ".\n";
        }
        // Next deal's trumps.
        if (n == 4 && ok == 4) trump_ = -1;
        else {
            static const int bySuccess[] = {kDiamonds, kSpades, kHearts, kClubs};
            trump_ = bySuccess[std::min(ok, 3)];
        }
        const int top = *std::max_element(scores_.begin(), scores_.end());
        if (top >= kTarget) {
            for (int s = 0; s < n; ++s) {
                totals_[static_cast<size_t>(s)] += scores_[static_cast<size_t>(s)];
                if (scores_[static_cast<size_t>(s)] >= kTarget) totals_[static_cast<size_t>(s)] += 100;
            }
            if (!rubber() || gameNo_ >= rubberGames()) {
                phase_ = kOver;
                sum << "\n" << resultText();
                note(resultText());
                notePause(sum.str());
                return;
            }
            sum << "\nGame " << gameNo_ << " is over: scores go into the rubber (100 more for reaching 100).";
            note("Game " + std::to_string(gameNo_) + " is over.");
            ++gameNo_;
            std::fill(scores_.begin(), scores_.end(), 0);
            trump_ = -1;
        } else {
            sum << "\nNext deal: " << (trump_ >= 0 ? std::string(suitName(trump_)) + " are trumps" : std::string("no trumps"))
                << " (" << ok << (ok == 1 ? " player" : " players") << " made their bid).";
        }
        notePause(sum.str());
        startDeal();
    }

    // ---- Computer players -----------------------------------------------------

    // Bid choices best first: three cards whose value is closest to the
    // tricks the other cards should take.
    std::vector<std::vector<int>> bestBids(int seat, size_t count) const {
        const auto& h = hands_[static_cast<size_t>(seat)];
        struct Cand {
            int cost;
            std::vector<int> cards;
        };
        std::vector<Cand> all;
        for (size_t i = 0; i < h.size(); ++i)
            for (size_t j = i + 1; j < h.size(); ++j)
                for (size_t k = j + 1; k < h.size(); ++k) {
                    std::vector<Card> rest;
                    for (size_t x = 0; x < h.size(); ++x)
                        if (x != i && x != j && x != k) rest.push_back(h[x]);
                    // The pack is shorter with three: count as if 52/36 of the cards were dealt.
                    int est = tricks::estimateTricks10(rest, trump_, seats() == 3 ? 4 : seats());
                    const std::vector<Card> bid = {h[i], h[j], h[k]};
                    int b = bidOf(bid);
                    if (seats() == 4 && b == 0 && est > 60) b = 10;
                    int cost = std::abs(est - b * 10) * 10;
                    // Lay aside low cards, keep the high ones for tricks.
                    for (Card c : bid) cost += rankOf(c) - 6;
                    all.push_back({cost, {h[i], h[j], h[k]}});
                }
        std::stable_sort(all.begin(), all.end(), [](const Cand& a, const Cand& b) { return a.cost < b.cost; });
        std::vector<std::vector<int>> out;
        for (size_t i = 0; i < all.size() && i < count; ++i) out.push_back(all[i].cards);
        return out;
    }

    std::vector<int> chooseBid(int seat, int level, tabletop::Rng& rng) const {
        if (level <= 1) {
            // A beginner: one of the better choices, not always the best.
            auto top = bestBids(seat, 12);
            return top[static_cast<size_t>(rng.below(static_cast<int>(top.size())))];
        }
        return bestBids(seat, 1).front();
    }

    int choosePremium(int seat, int level, tabletop::Rng& rng) const {
        const auto& h = hands_[static_cast<size_t>(seat)];
        const int bid = bidOf(bidCards_[static_cast<size_t>(seat)]);
        const int est = tricks::estimateTricks10(h, trump_, seats() == 3 ? 4 : seats());
        if (level <= 1) return premiumAllowed(kDeclare) && rng.below(12) == 0 ? kDeclare : kNone;
        // Declare a bid of nothing, or one the hand is sure of.
        int sure = 0;
        for (Card c : h) sure += rankOf(c) == kAce || (trump_ >= 0 && suitOf(c) == trump_ && rankOf(c) >= kKing);
        const bool safe = (bid == 0 && est <= 3) || (bid > 0 && sure == bid && std::abs(est - bid * 10) <= 3);
        if (!safe) return kNone;
        return premiumAllowed(kDeclare) ? kDeclare : kNone;
    }

    int wantTricks(int seat) const {
        const int b = bidOf(bidCards_[static_cast<size_t>(seat)]);
        const int w = won_[static_cast<size_t>(seat)];
        if (seats() == 4 && b == 0 && w > 0) return +1; // three diamonds: now all ten
        return w < b ? +1 : -1;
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
        v.unseen = unseenBy(seat, tricks::maskOf(pack()), tricks::maskOf(bidCards_[static_cast<size_t>(seat)]));
        return tricks::choosePlay(v, wantTricks(seat), level, rng);
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<NinetyNine>(s); }

} // namespace

namespace classic {
std::unique_ptr<Match> rigNinetyNine(const Setup& s, const Rig& r) { return std::make_unique<NinetyNine>(s, r); }
std::vector<int> ninetyNineScores(const Match& m) { return static_cast<const NinetyNine&>(m).scoreList(); }
} // namespace classic

const GameInfo& ninetyNineInfo() {
    static const GameInfo info{
        "ninetynine",
        "Ninety-Nine",
        "Trick-taking",
        "Bid with three of your own cards.",
        3,
        4,
        3,
        false,
        {
            {"premiums", "Premiums", "Whether one player may declare (30) or reveal (60) before play.",
             {"Declare and reveal", "Declare only", "None"}, 0},
            {"match", "Match", "One game to 100, or a rubber of one game per player.", {"One game", "Rubber"}, 0},
        },
        &create,
        10, // tutorialSeed: you lead, with a strong club suit and low cards to bid with
    };
    return info;
}

} // namespace ct
