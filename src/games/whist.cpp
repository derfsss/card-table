// Whist (docs/rules/whist.md): classic English short whist, two
// partnerships, one point for each trick over six.
#include <algorithm>
#include <sstream>

#include "cards/table.hpp"
#include "families/tricks/rig.hpp"
#include "families/tricks/trickmatch.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using tricks::Play;

enum Opt { kOptGame, kOptHonours, kOptRubber, kOptTrumps };
enum ActType { kPlay = 0 };
enum Phase { kPlaying, kOver };
constexpr int kZoneTrumpCard = 1;

class Whist : public tricks::TrickMatch {
public:
    explicit Whist(const Setup& s) : TrickMatch(s) {
        dealer_ = rng_.below(4);
        startHand();
    }

    // Tests: a deal set by hand.
    Whist(const Setup& s, const tricks::Rig& r) : TrickMatch(s) {
        dealer_ = (r.dealer + 3) % 4; // startHand moves the deal on
        if (r.scores.size() >= 2) scores_[0] = r.scores[0], scores_[1] = r.scores[1];
        startHand();
        hands_ = r.hands;
        trumpCard_ = r.turnUp;
        if (trumpCard_ != kNoCard) trump_ = suitOf(trumpCard_);
        trumpShown_ = trumpCard_ != kNoCard;
        computeHonours();
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Whist>(*this); }
    std::vector<int> scoreList() const { return {scores_[0], scores_[1], games_[0], games_[1]}; }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        if (phase_ == kOver) return {};
        return {turn_};
    }

    bool isLegal(const Action& a) const override {
        if (phase_ != kPlaying || a.type != kPlay || a.seat != turn_ || a.args.size() != 1) return false;
        return hasCard(legalPlays(a.seat), a.args[0]);
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (phase_ == kPlaying && seat == turn_)
            for (Card c : legalPlays(seat)) v.push_back({kPlay, seat, {c}});
        return v;
    }

    std::vector<int> standings() const override {
        const int w = winningTeam();
        return teamStandings(w);
    }

    std::vector<int> winners() const override {
        const int w = winningTeam();
        return {w, w + 2};
    }

    std::string resultText() const override {
        const int w = winningTeam();
        if (rubber())
            return tricks::pairName(*this, w, w + 2) + " win the rubber, " + std::to_string(games_[w]) + " games to " +
                   std::to_string(games_[1 - w]) + "!";
        return tricks::pairName(*this, w, w + 2) + " win " + std::to_string(scores_[w]) + " to " +
               std::to_string(scores_[1 - w]) + "!";
    }

    std::vector<ResultLine> resultLines() const override {
        const int w = winningTeam();
        auto score = [&](int t) { return rubber() ? countOf(games_[t], "game") : countOf(scores_[t], "point"); };
        return resultSides({{{w, w + 2}, score(w)}, {{1 - w, 3 - w}, score(1 - w)}});
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        if (phase_ != kPlaying) return {};
        const auto legal = legalPlays(seat);
        if (level >= 3 && legal.size() > 1) {
            std::vector<Action> cands;
            for (Card c : legal) cands.push_back({kPlay, seat, {c}});
            return searchBest(seat, cands, std::max(10, 160 / static_cast<int>(legal.size())), rng);
        }
        return {kPlay, seat, {heuristicPlay(seat, level, rng)}};
    }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int v = std::max(0, viewer), partner = (v + 2) % 4;
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Whist. You play in a partnership with " + seatName(partner) +
                         ", who sits opposite you, against " + tricks::pairName(*this, (v + 1) % 4, (v + 3) % 4) +
                         ". All 52 cards are dealt, 13 each, and there are 13 tricks. The side that wins more than six "
                         "of them scores one point for each trick over six. The first side to " +
                         std::to_string(target()) + " points wins.",
                     kPointNothing});
        t.push_back({"These are your cards, sorted by suit. Only you can see them.", kZoneHand});
        t.push_back({"This is your partner, " + seatName(partner) +
                         ". Every trick either of you wins counts for your side, so help each other.",
                     kZoneOpponent + partner});
        t.push_back({"These are your opponents, one on each side of you. Partners never sit next to each other.",
                     kZoneOpponent + (v + 1) % 4});
        if (trumpShown_)
            t.push_back({"The dealer's last card is turned up for everyone to see. Its suit, " + suitWord(trump_) +
                             ", is trumps for this hand: any trump beats any card of another suit. The dealer "
                             "takes the card back when it is their turn to play.",
                         kZoneTrumpCard});
        else
            t.push_back({trump_ >= 0 ? "This hand " + suitWord(trump_) +
                                           " are trumps: any trump beats any card of another suit."
                                     : std::string("This hand has no trumps: only the suit led can win a trick."),
                         kPointSidebar});
        t.push_back({"A trick: the leader plays any card, then each player in turn (clockwise) plays one. You must "
                     "play the suit that was led if you can. If you can't, play any card: a trump wins the trick "
                     "unless someone plays a higher trump. Otherwise the highest card of the suit led wins. The "
                     "winner leads the next trick.",
                     kPointNothing});
        t.push_back({"The name plates show how many tricks each player's side has won this hand: partners share "
                     "one count.",
                     kPointTags});
        t.push_back({"The scores, the trump suit and the dealer are here.", kPointSidebar});
        t.push_back({"Every card played and every trick won is written here, newest at the bottom.", kPointLog});
        t.push_back({"This line always says what to do now. Rules shows the full rules at any time. To play a card, "
                     "click it.",
                     kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        const int side = seat % 2;
        std::string t = "Your side has won " + std::to_string(tricks_[side]) + (tricks_[side] == 1 ? " trick" : " tricks") +
                        " this hand and needs 7 to score. ";
        if (seat != turn_) return t + "Waiting for " + seatName(turn_) + " to play.";
        return t + playHelp(seat, legalPlays(seat), rules(), (seat + 2) % 4, +1);
    }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc;
        const bool seated = viewer >= 0 && viewer < 4;
        std::vector<int> counts(4);
        std::vector<std::string> line2(4);
        for (int s = 0; s < 4; ++s) {
            counts[static_cast<size_t>(s)] = static_cast<int>(hands_[static_cast<size_t>(s)].size());
            // Tricks are counted for the side, not the player.
            line2[static_cast<size_t>(s)] =
                "side has " + countOf(tricks_[s % 2], "trick") + (s == dealer_ ? "  (dealer)" : "");
        }
        addTable(sc, viewer, 4, counts, line2, waitingOn());
        if (!trick_.empty()) addCentre(sc, viewer, 4, trick_, -1);
        else if (!lastTrick_.empty()) addCentre(sc, viewer, 4, lastTrick_, lastWinner_);
        if (trumpShown_) {
            Zone z;
            z.id = kZoneTrumpCard;
            z.lay = Lay::Pile;
            // Away from the trick and the seats: it belongs to the dealer,
            // who still holds it (so in the dealer's own view it is dimmed:
            // the card in the hand is the one to play).
            z.x = 975;
            z.y = 440;
            z.label = viewer == dealer_ ? "Your trump card" : "Dealer's trump card";
            SceneCard c{trumpCard_, true};
            c.dim = viewer == dealer_;
            z.cards.push_back(c);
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
        if (phase_ == kOver) sc.prompt = resultText();
        else if (seated && viewer == turn_) sc.prompt = trick_.empty() ? "Your lead." : "Your turn: follow suit if you can.";
        else sc.prompt = "Waiting for " + seatName(turn_) + ".";

        sc.sidebar.push_back("Hand " + std::to_string(handNo_) + "   game to " + std::to_string(target()));
        sc.sidebar.push_back("Trumps: " + std::string(trump_ >= 0 ? suitName(trump_) : "none (no trumps)"));
        sc.sidebar.push_back("Dealer: " + seatName(dealer_));
        sc.sidebar.push_back("");
        for (int t = 0; t < 2; ++t) {
            sc.sidebar.push_back(tricks::pairName(*this, t, t + 2) + ":");
            std::string l = "   " + countOf(scores_[t], "point") + ", " + countOf(tricks_[t], "trick") + " this hand";
            sc.sidebar.push_back(l);
            if (rubber()) sc.sidebar.push_back("   games won: " + std::to_string(games_[t]));
        }
        if (honoursOn()) sc.sidebar.push_back("Honours scored: A K Q J of trumps");
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer < 0 || viewer >= 4 || phase_ != kPlaying || viewer != turn_) return r;
        const auto shown = sortedHand(hands_[static_cast<size_t>(viewer)]);
        if (p.kind == Pick::CardPick && p.zone == kZoneHand && p.index >= 0 && p.index < static_cast<int>(shown.size())) {
            const Action a{kPlay, viewer, {shown[static_cast<size_t>(p.index)]}};
            if (isLegal(a)) {
                r.act = true;
                r.action = a;
                sel.clear();
            }
        }
        return r;
    }

protected:
    void doApply(const Action& a) override {
        const Card c = a.args[0];
        removeCards(hands_[static_cast<size_t>(a.seat)], {c});
        note(seatName(a.seat) + " plays the " + cardName(c) + ".");
        noteFollow(a.seat, c, rules());
        trick_.push_back({a.seat, c});
        if (a.seat == dealer_) trumpShown_ = false;
        if (trick_.size() < 4) {
            turn_ = (turn_ + 1) % 4;
            return;
        }
        const int w = tricks::winner(trick_, rules());
        ++tricks_[w % 2];
        ++gameTricks_[static_cast<size_t>(w)];
        note(seatName(w) + " wins the trick.");
        for (const Play& p : trick_) played_ |= tricks::bit(p.second);
        lastTrick_ = trick_;
        lastWinner_ = w;
        trick_.clear();
        turn_ = w;
        if (hands_[static_cast<size_t>(w)].empty()) endHand();
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // Other hands are unknown, except the turned-up trump card while
        // the dealer still holds it.
        std::vector<std::vector<Card*>> slots(4);
        for (int s = 0; s < 4; ++s) {
            if (s == seat) continue;
            for (Card& c : hands_[static_cast<size_t>(s)])
                if (!(s == dealer_ && c == trumpCard_)) slots[static_cast<size_t>(s)].push_back(&c);
        }
        shuffleHidden(slots, rules(), rng);
    }

    Action normalAction(int seat, tabletop::Rng& rng) const override { return {kPlay, seat, {heuristicPlay(seat, 2, rng)}}; }
    long long handValue(int seat) const override { return lastTricks_[seat % 2] - lastTricks_[1 - seat % 2]; }

private:
    int scores_[2] = {0, 0}, games_[2] = {0, 0}, tricks_[2] = {0, 0}, lastTricks_[2] = {0, 0};
    int dealer_ = 0, handNo_ = 0, trump_ = -1;
    Card trumpCard_ = kNoCard;
    bool trumpShown_ = false;
    int honoursTeam_ = -1, honoursPts_ = 0;
    Phase phase_ = kPlaying;

    int target() const {
        static const int v[] = {5, 7, 10};
        return v[std::clamp(setup_.opt(kOptGame), 0, 2)];
    }
    bool honoursOn() const { return setup_.opt(kOptHonours) == 1; }
    bool rubber() const { return setup_.opt(kOptRubber) == 1; }
    tricks::TrickRules rules() const { return tricks::TrickRules{trump_}; }

    int winningTeam() const {
        if (rubber() && games_[0] != games_[1]) return games_[0] > games_[1] ? 0 : 1;
        return scores_[1] > scores_[0] ? 1 : 0;
    }

    void startHand() {
        ++handNo_;
        dealer_ = (dealer_ + 1) % 4;
        std::vector<Card> deck = makeDeck();
        rng_.shuffle(deck);
        hands_.assign(4, {});
        for (size_t i = 0; i < deck.size(); ++i) hands_[(static_cast<size_t>(dealer_) + 1 + i) % 4].push_back(deck[i]);
        trick_.clear();
        lastTrick_.clear();
        lastWinner_ = -1;
        played_ = 0;
        voids_.assign(4, 0);
        tricks_[0] = tricks_[1] = 0;
        turn_ = (dealer_ + 1) % 4;
        const int mode = setup_.opt(kOptTrumps);
        static const int cycle[] = {kHearts, kDiamonds, kSpades, kClubs, -1};
        if (mode == 0) {
            trumpCard_ = deck.back(); // the dealer's last card
            trump_ = suitOf(trumpCard_);
            trumpShown_ = true;
        } else {
            trumpCard_ = kNoCard;
            trumpShown_ = false;
            trump_ = cycle[(handNo_ - 1) % (mode == 1 ? 4 : 5)];
        }
        computeHonours();
        note("Hand " + std::to_string(handNo_) + ": " + seatName(dealer_) + " deals. " +
             (trump_ >= 0 ? std::string(suitName(trump_)) + " are trumps" : std::string("No trumps")) +
             (trumpCard_ != kNoCard ? " (the " + cardName(trumpCard_) + " is turned up)." : "."));
    }

    void computeHonours() {
        honoursTeam_ = -1;
        honoursPts_ = 0;
        if (trump_ < 0) return;
        int held[2] = {0, 0};
        for (int s = 0; s < 4; ++s)
            for (Card c : hands_[static_cast<size_t>(s)])
                if (suitOf(c) == trump_ && rankOf(c) >= kJack) ++held[s % 2];
        for (int t = 0; t < 2; ++t)
            if (held[t] >= 3) {
                honoursTeam_ = t;
                honoursPts_ = held[t] == 4 ? 4 : 2;
            }
    }

    std::vector<Card> legalPlays(int seat) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        if (trick_.empty()) return hand;
        return tricks::mayFollow(hand, suitOf(trick_[0].second), rules());
    }

    std::string sideName(int t) const { return tricks::pairName(*this, t, t + 2); }

    void endHand() {
        ++handsDone_;
        lastTricks_[0] = tricks_[0];
        lastTricks_[1] = tricks_[1];
        const int w = tricks_[0] > tricks_[1] ? 0 : 1;
        const int odd = tricks_[w] - 6;
        const int before[2] = {scores_[0], scores_[1]};
        std::ostringstream sum;
        sum << "End of hand " << handNo_ << "\n\n";
        sum << sideName(w) << " took " << tricks_[w] << " tricks: " << odd << (odd == 1 ? " point" : " points") << ".\n";
        sum << sideName(1 - w) << " took " << tricks_[1 - w] << ".\n";
        scores_[w] += odd;
        note(sideName(w) + " score " + std::to_string(odd) + " for " + std::to_string(tricks_[w]) + " tricks.");
        int gameTeam = scores_[w] >= target() ? w : -1;
        if (honoursOn() && honoursTeam_ >= 0) {
            const int t = honoursTeam_;
            const std::string what = sideName(t) + (honoursPts_ == 4 ? " held all four honours" : " held three honours");
            if (gameTeam >= 0) {
                sum << what << ", but the game is already won.\n";
            } else if (before[t] >= target() - 1) {
                sum << what << ", but may not score them one point short of game.\n";
            } else {
                scores_[t] += honoursPts_;
                sum << what << ": " << honoursPts_ << " points.\n";
                note(what + ": " + std::to_string(honoursPts_) + " points.");
                if (scores_[t] >= target()) gameTeam = t;
            }
        }
        sum << "\nScore: " << sideName(0) << " " << scores_[0] << ", " << sideName(1) << " " << scores_[1] << ".";
        if (gameTeam >= 0) {
            ++games_[gameTeam];
            sum << "\n" << sideName(gameTeam) << " win the game.";
            note(sideName(gameTeam) + " win the game.");
            if (!rubber() || games_[gameTeam] >= 2) {
                phase_ = kOver;
                sum << "\n\n" << resultText();
                note(resultText());
                notePause(sum.str());
                return;
            }
            sum << "\nGames: " << games_[0] << " to " << games_[1] << ". A new game starts.";
            scores_[0] = scores_[1] = 0;
        }
        notePause(sum.str());
        startHand();
    }

    // ---- Computer players -----------------------------------------------------

    Card heuristicPlay(int seat, int level, tabletop::Rng& rng) const {
        tricks::PlayView v;
        v.hand = &hands_[static_cast<size_t>(seat)];
        v.legal = legalPlays(seat);
        v.trick = &trick_;
        v.rules = rules();
        v.seat = seat;
        v.partner = (seat + 2) % 4;
        v.inTrick = 4;
        v.unseen = unseenBy(seat, ~tricks::Mask(0));
        return tricks::choosePlay(v, +1, level, rng);
    }

    friend std::vector<int> tricks::whistScores(const Match& m);
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Whist>(s); }

} // namespace

namespace tricks {
std::unique_ptr<Match> rigWhist(const Setup& s, const Rig& r) { return std::make_unique<Whist>(s, r); }
std::vector<int> whistScores(const Match& m) { return static_cast<const Whist&>(m).scoreList(); }
} // namespace tricks

const GameInfo& whistInfo() {
    static const GameInfo info{
        "whist",
        "Whist",
        "Trick-taking",
        "The classic partnership game of tricks and trumps.",
        4,
        4,
        4,
        false,
        {
            {"game", "Game", "The points a side needs to win a game.", {"5", "7", "10"}, 0},
            {"honours", "Honours", "A side dealt three or four of the top trumps (A K Q J) scores 2 or 4 points.",
             {"Not counted", "Counted"}, 0},
            {"rubber", "Match", "One game, or a rubber: the first side to win two games.", {"One game", "Rubber"}, 0},
            {"trumps", "Trumps", "How each hand's trump suit is chosen.",
             {"Dealer's last card", "Fixed rotation", "Rotation with a no-trump hand"}, 0},
        },
        &create,
        17, // tutorialSeed: you bid or lead first, with a hand that shows the main moves
    };
    return info;
}

} // namespace ct
