// Euchre (docs/rules/euchre.md): North American four-handed Euchre with
// 24 cards, the bowers, ordering up and going alone.
#include <algorithm>
#include <sstream>

#include "cards/table.hpp"
#include "families/tricks/rig.hpp"
#include "families/tricks/trickmatch.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using tricks::Play;

enum Opt { kOptTarget, kOptStick, kOptAlone, kOptDefendAlone, kOptPartnerAlone, kOptSuper };
enum ActType { kOrder = 0, kPass = 1, kCall = 2, kDiscard = 3, kDefend = 4, kPlay = 5 };
enum Phase { kRound1, kDiscarding, kRound2, kDefending, kPlaying, kOver };
enum ButtonId { kBtnPass = 1, kBtnOrder = 2, kBtnAloneToggle = 3, kBtnPartner = 4, kBtnDefendAlone = 5, kBtnSuit = 10 };
constexpr int kZoneUpCard = 1;
constexpr int kAloneMark = -9; // the "go alone" toggle, kept in the selection

// The other suit of the same colour: clubs-spades, diamonds-hearts.
constexpr int sameColour(int suit) { return 3 - suit; }
int effSuit(Card c, int trump) {
    if (trump >= 0 && rankOf(c) == kJack && suitOf(c) == sameColour(trump)) return trump;
    return suitOf(c);
}
int effPower(Card c, int trump) {
    if (trump >= 0 && rankOf(c) == kJack) {
        if (suitOf(c) == trump) return 30;             // right bower
        if (suitOf(c) == sameColour(trump)) return 29; // left bower
    }
    return rankOf(c);
}
tricks::TrickRules rulesFor(int trump) { return tricks::TrickRules{trump, &effSuit, &effPower}; }

std::vector<Card> euchreDeck() {
    std::vector<Card> d;
    for (int s = 0; s < 4; ++s)
        for (int r = 9; r <= kAce; ++r) d.push_back(makeCard(s, r));
    return d;
}

class Euchre : public tricks::TrickMatch {
public:
    explicit Euchre(const Setup& s) : TrickMatch(s) {
        dealer_ = rng_.below(4);
        startHand();
    }

    Euchre(const Setup& s, const tricks::Rig& r) : TrickMatch(s) {
        dealer_ = (r.dealer + 3) % 4;
        if (r.scores.size() >= 2) scores_[0] = r.scores[0], scores_[1] = r.scores[1];
        startHand();
        hands_ = r.hands;
        upCard_ = r.turnUp;
        // The kitty: whatever is left of the 24 cards.
        kitty_.clear();
        for (Card c : euchreDeck()) {
            bool used = c == upCard_;
            for (const auto& h : hands_) used = used || hasCard(h, c);
            if (!used) kitty_.push_back(c);
        }
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Euchre>(*this); }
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
        case kPass:
            return (phase_ == kRound1 || (phase_ == kRound2 && !(stick() && a.seat == dealer_))) && a.args.empty();
        case kOrder:
            return phase_ == kRound1 && a.args.size() == 1 && aloneOk(a.seat, a.args[0]);
        case kCall:
            return phase_ == kRound2 && a.args.size() == 2 && a.args[0] >= 0 && a.args[0] < 4 &&
                   a.args[0] != suitOf(upCard_) && aloneOk(a.seat, a.args[1]);
        case kDiscard: return phase_ == kDiscarding && a.args.size() == 1 && hasCard(hand, a.args[0]);
        case kDefend:
            return phase_ == kDefending && a.args.size() == 1 && (a.args[0] == 0 || a.args[0] == 1);
        case kPlay: return phase_ == kPlaying && a.args.size() == 1 && hasCard(legalPlays(a.seat), a.args[0]);
        }
        return false;
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (seat != turn_ || phase_ == kOver) return v;
        auto add = [&](const Action& a) {
            if (isLegal(a)) v.push_back(a);
        };
        switch (phase_) {
        case kRound1:
            add({kPass, seat, {}});
            add({kOrder, seat, {0}});
            add({kOrder, seat, {1}});
            break;
        case kRound2:
            add({kPass, seat, {}});
            for (int s = 0; s < 4; ++s) {
                add({kCall, seat, {s, 0}});
                add({kCall, seat, {s, 1}});
            }
            break;
        case kDiscarding:
            for (Card c : hands_[static_cast<size_t>(seat)]) v.push_back({kDiscard, seat, {c}});
            break;
        case kDefending:
            add({kDefend, seat, {0}});
            add({kDefend, seat, {1}});
            break;
        case kPlaying:
            for (Card c : legalPlays(seat)) v.push_back({kPlay, seat, {c}});
            break;
        case kOver: break;
        }
        return v;
    }

    std::vector<int> standings() const override {
        const int w = scores_[1] > scores_[0] ? 1 : 0;
        return teamStandings(w);
    }

    std::vector<int> winners() const override {
        const int w = scores_[1] > scores_[0] ? 1 : 0;
        return {w, w + 2};
    }

    std::string resultText() const override {
        const int w = scores_[1] > scores_[0] ? 1 : 0;
        return tricks::pairName(*this, w, w + 2) + " win " + std::to_string(scores_[w]) + " to " +
               std::to_string(scores_[1 - w]) + "!";
    }

    std::vector<ResultLine> resultLines() const override {
        const int w = scores_[1] > scores_[0] ? 1 : 0;
        return resultSides({{{w, w + 2}, countOf(scores_[w], "point")}, {{1 - w, 3 - w}, countOf(scores_[1 - w], "point")}});
    }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int v = std::max(0, viewer), partner = (v + 2) % 4;
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Euchre. You and " + seatName(partner) + " (opposite you) play against " +
                         tricks::pairName(*this, (v + 1) % 4, (v + 3) % 4) +
                         ". Only 24 cards are used (9, 10, J, Q, K, A) and everyone gets 5. One side chooses "
                         "trumps and must then win at least 3 of the 5 tricks. The first side to " +
                         std::to_string(target()) + " points wins.",
                     kPointNothing});
        t.push_back({"These are your five cards.", kZoneHand});
        t.push_back({"This is your partner, " + seatName(partner) + ".", kZoneOpponent + partner});
        t.push_back({"This card is turned up after the deal. In the first round of bidding, each player in turn may "
                     "'order it up': its suit becomes trumps and the dealer takes the card into their hand. Or "
                     "pass. If all four pass, the card is turned down and each player may name another suit as "
                     "trumps, or pass again.",
                     kZoneUpCard});
        t.push_back({"The bowers: in trumps, the Jack is the highest card (the right bower), and the other Jack of "
                     "the same colour is second (the left bower) - it counts as a trump, not as its own suit. "
                     "Then come the Ace, King, Queen, 10 and 9 of trumps.",
                     kPointNothing});
        t.push_back({"The side that chose trumps (the makers) scores 1 point for 3 or 4 tricks and 2 for all 5. If "
                     "they win fewer than 3, they are 'euchred' and the other side scores 2. A player with a very "
                     "strong hand may go alone: their partner sits out, and winning all 5 tricks scores 4.",
                     kPointNothing});
        t.push_back({"Name plates show who made trumps, who is alone, and each side's tricks.", kPointTags});
        t.push_back({"The scores, trumps and the dealer are here.", kPointSidebar});
        t.push_back({"Every bid and trick is written here.", kPointLog});
        t.push_back({"This line says what to do now; when you have a choice, buttons appear above your cards.",
                     kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        if (seat != turn_) return "Waiting for " + seatName(turn_) + ".";
        const int up = suitOf(upCard_);
        const std::string bowerText = "The Jack of trumps is the best card, the other Jack of the same colour the "
                                      "second best.";
        switch (phase_) {
        case kRound1: {
            std::string t = "First round of bidding. If you order up the " + cardName(upCard_) + ", " +
                            suitWord(up) + " become trumps, your side must win 3 of the 5 tricks, and " +
                            (seat == dealer_ ? std::string("you (the dealer) take the card and throw one away. ")
                                             : seatName(dealer_) + " (the dealer) takes the card. ");
            if (seat != dealer_ && (seat + dealer_) % 2 == 1)
                t += "The dealer is on the other side, so this gives them a trump. ";
            t += "Rule of thumb: order up with three trumps (a Jack of the same colour counts), or two and an Ace. ";
            if (aloneAllowed()) t += "Go alone only if you could win all five tricks by yourself.";
            return t;
        }
        case kRound2: {
            std::string t = "Second round: the " + cardName(upCard_) + " was turned down, so " + suitWord(up) +
                            " can't be trumps now. Name another suit as trumps, or pass. ";
            if (stick() && seat == dealer_) t += "Everyone else passed and you are the dealer, so you must name a suit. ";
            return t + "Rule of thumb: name a suit where you hold three or more cards including a Jack (that Jack "
                       "would be the right bower). " + bowerText;
        }
        case kDiscarding:
            return "You took the " + cardName(upCard_) + " into your hand, so you have six cards: throw one away "
                   "(click it). Keep your trumps and Aces. Throwing away the only card of a suit is good: then you "
                   "can trump that suit.";
        case kDefending:
            return seatName(maker_) + " made " + suitWord(trump_) +
                   " trumps. You may defend alone (your partner sits out): if you then stop the makers winning 3 "
                   "tricks, your side scores 4 instead of 2. Usually play with your partner.";
        default: break;
        }
        const int team = seat % 2;
        std::string t = std::string(suitName(trump_)) + " are trumps. Your side has " + std::to_string(tricks_[team]) +
                        (tricks_[team] == 1 ? " trick" : " tricks") + (team == maker_ % 2 ? " and needs 3. " : "; the makers need 3, so stop them. ");
        if (!trick_.empty() && rankOf(trick_[0].second) == kJack && effSuit(trick_[0].second, trump_) == trump_ &&
            suitOf(trick_[0].second) != trump_)
            t += "The left bower was led: it is a trump, so you must follow with a trump if you can. ";
        bool left = false;
        for (Card c : hands_[static_cast<size_t>(seat)]) left = left || (rankOf(c) == kJack && suitOf(c) == sameColour(trump_));
        if (left) t += "Your Jack of " + suitWord(sameColour(trump_)) + " is the left bower: it counts as a trump. ";
        return t + playHelp(seat, legalPlays(seat), rules(), sitter_ == (seat + 2) % 4 ? -1 : (seat + 2) % 4, +1);
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        if (phase_ == kPlaying) {
            const auto legal = legalPlays(seat);
            if (level >= 3 && legal.size() > 1) {
                std::vector<Action> cands;
                for (Card c : legal) cands.push_back({kPlay, seat, {c}});
                return searchBest(seat, cands, 100, rng);
            }
            return {kPlay, seat, {heuristicPlay(seat, level, rng)}};
        }
        if (phase_ == kDiscarding) return {kDiscard, seat, {chooseDiscard(seat)}};
        // Bidding: the Expert bids as the Normal player does. (A search over
        // order up / pass, scored on this hand alone, measured weaker.)
        return heuristicBid(seat, level, rng);
    }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc;
        const bool seated = viewer >= 0 && viewer < 4;
        std::vector<int> counts(4);
        std::vector<std::string> line2(4);
        for (int s = 0; s < 4; ++s) {
            counts[static_cast<size_t>(s)] = static_cast<int>(hands_[static_cast<size_t>(s)].size());
            // Tricks are the side's (partners share one count).
            std::vector<std::string> parts;
            if (trump_ >= 0) parts.push_back("side has " + countOf(tricks_[s % 2], "trick"));
            if (s == maker_) parts.push_back(alone_[s] ? "maker, alone" : "maker");
            else if (alone_[s]) parts.push_back("alone");
            if (s == sitter_ || s == sitter2_) parts.push_back("sits out");
            if (passed(s)) parts.push_back("passed");
            if (s == dealer_) parts.push_back("(dealer)");
            std::string l;
            for (const std::string& p : parts) l += (l.empty() ? "" : "  ") + p;
            line2[static_cast<size_t>(s)] = l;
        }
        addTable(sc, viewer, 4, counts, line2, waitingOn());
        if (!trick_.empty()) addCentre(sc, viewer, 4, trick_, -1);
        else if (!lastTrick_.empty()) addCentre(sc, viewer, 4, lastTrick_, lastWinner_);
        if (phase_ == kRound1 || phase_ == kRound2) {
            Zone z;
            z.id = kZoneUpCard;
            z.lay = Lay::Pile;
            z.x = kScreenW / 2 - kCardW / 2; // the middle: no trick is in play while bidding
            z.y = 270;
            z.label = phase_ == kRound1 ? "Up card" : "Turned down";
            SceneCard c{upCard_, true};
            c.dim = phase_ == kRound2;
            z.cards.push_back(c);
            sc.zones.push_back(z);
        }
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
        const bool alone = aloneChosen(sel);
        switch (phase_) {
        case kRound1:
            if (myTurn) {
                sc.prompt = (viewer == dealer_ ? "Pick up the " : "Order up the ") + cardName(upCard_) +
                            (alone ? " and go alone, or pass?" : ", or pass?");
                sc.buttons.push_back({kBtnPass, "Pass"});
                sc.buttons.push_back({kBtnOrder, std::string(viewer == dealer_ ? "Pick up" : "Order up") + (alone ? ", alone" : ""),
                                      isLegal({kOrder, viewer, {alone ? 1 : 0}})});
                // A switch: its label says what pressing it does.
                if (aloneAllowed()) sc.buttons.push_back({kBtnAloneToggle, alone ? "Play with partner" : "Go alone"});
            } else {
                sc.prompt = "Waiting for " + seatName(turn_) + " to order up or pass.";
            }
            break;
        case kRound2:
            if (myTurn) {
                sc.prompt = "Name trumps (not " + suitWord(suitOf(upCard_)) + ")" + (alone ? " and go alone" : "") +
                            (stick() && viewer == dealer_ ? ": the dealer must choose." : ", or pass.");
                if (isLegal({kPass, viewer, {}})) sc.buttons.push_back({kBtnPass, "Pass"});
                for (int s = 0; s < 4; ++s)
                    if (s != suitOf(upCard_))
                        sc.buttons.push_back({kBtnSuit + s, suitName(s), isLegal({kCall, viewer, {s, alone ? 1 : 0}})});
                if (aloneAllowed()) sc.buttons.push_back({kBtnAloneToggle, alone ? "Play with partner" : "Go alone"});
            } else {
                sc.prompt = "Waiting for " + seatName(turn_) + " to name trumps or pass.";
            }
            break;
        case kDiscarding:
            sc.prompt = myTurn ? "Click a card to throw away." : "Waiting for " + seatName(dealer_) + " to throw a card away.";
            break;
        case kDefending:
            if (myTurn) {
                sc.prompt = seatName(maker_) + " made " + suitWord(trump_) + " trumps. Defend alone?";
                sc.buttons.push_back({kBtnPartner, "Play with partner"});
                sc.buttons.push_back({kBtnDefendAlone, "Defend alone"});
            } else {
                sc.prompt = "Waiting for " + seatName(turn_) + ".";
            }
            break;
        case kPlaying:
            sc.prompt = myTurn ? (trick_.empty() ? "Your lead." : "Your turn: follow suit if you can.")
                               : "Waiting for " + seatName(turn_) + ".";
            break;
        case kOver: sc.prompt = resultText(); break;
        }

        sc.sidebar.push_back("Hand " + std::to_string(handNo_) + "   game to " + std::to_string(target()));
        sc.sidebar.push_back("Dealer: " + seatName(dealer_));
        if (trump_ >= 0)
            sc.sidebar.push_back("Trumps: " + std::string(suitName(trump_)) + " (" + seatName(maker_) +
                                 (alone_[maker_] ? ", alone)" : ")"));
        else
            sc.sidebar.push_back(phase_ == kRound1 ? "Bidding: first round" : "Bidding: second round");
        sc.sidebar.push_back("");
        for (int t = 0; t < 2; ++t) {
            sc.sidebar.push_back(tricks::pairName(*this, t, t + 2) + ":");
            sc.sidebar.push_back("   " + countOf(scores_[t], "point") +
                                 (trump_ >= 0 ? ", " + countOf(tricks_[t], "trick") : ""));
        }
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer != turn_ || phase_ == kOver) return r;
        const bool alone = aloneChosen(sel);
        Action a;
        if (p.kind == Pick::CardPick && p.zone == kZoneHand) {
            const auto shown = shownHand(viewer);
            if (p.index < 0 || p.index >= static_cast<int>(shown.size())) return r;
            const Card c = shown[static_cast<size_t>(p.index)];
            if (phase_ == kDiscarding) a = {kDiscard, viewer, {c}};
            else if (phase_ == kPlaying) a = {kPlay, viewer, {c}};
            else return r;
        } else if (p.kind == Pick::ButtonPick) {
            switch (p.button) {
            case kBtnPass: a = {kPass, viewer, {}}; break;
            case kBtnOrder: a = {kOrder, viewer, {alone ? 1 : 0}}; break;
            case kBtnAloneToggle:
                sel.clear();
                if (!alone) sel.push_back({Pick::ButtonPick, kAloneMark, 1, kAloneMark});
                return r;
            case kBtnPartner: a = {kDefend, viewer, {0}}; break;
            case kBtnDefendAlone: a = {kDefend, viewer, {1}}; break;
            default:
                if (p.button >= kBtnSuit && p.button < kBtnSuit + 4) a = {kCall, viewer, {p.button - kBtnSuit, alone ? 1 : 0}};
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
        case kPass:
            note(seatName(a.seat) + " passes.");
            if (a.seat != dealer_) {
                turn_ = (turn_ + 1) % 4;
            } else if (phase_ == kRound1) {
                phase_ = kRound2;
                turn_ = (dealer_ + 1) % 4;
                note("The " + cardName(upCard_) + " is turned down.");
            } else {
                note("Everyone passed: the cards are dealt again.");
                // A hand with no score: searches stop here (the next deal is not theirs to see).
                ++handsDone_;
                lastGain_[0] = lastGain_[1] = 0;
                startHand();
            }
            return;
        case kOrder:
            note(seatName(a.seat) + (a.seat == dealer_ ? " picks up the " : " orders up the ") + cardName(upCard_) +
                 (a.args[0] ? " and goes alone!" : "."));
            makeTrump(a.seat, suitOf(upCard_), a.args[0] == 1);
            if (sitter_ == dealer_) {
                kitty_.push_back(upCard_); // the dealer sits out and doesn't take the card
                afterMaking();
            } else {
                hands_[static_cast<size_t>(dealer_)].push_back(upCard_);
                upTaken_ = true;
                phase_ = kDiscarding;
                turn_ = dealer_;
            }
            return;
        case kCall:
            note(seatName(a.seat) + " names " + suitWord(a.args[0]) + " as trumps" + (a.args[1] ? " and goes alone!" : "."));
            kitty_.push_back(upCard_);
            makeTrump(a.seat, a.args[0], a.args[1] == 1);
            afterMaking();
            return;
        case kDiscard:
            removeCards(hand, {a.args[0]});
            discard_ = a.args[0];
            note(seatName(a.seat) + " throws a card away.");
            note("You threw away the " + cardName(a.args[0]) + ".", a.seat);
            afterMaking();
            return;
        case kDefend:
            if (a.args[0] == 1) {
                alone_[a.seat] = true;
                sitter2_ = (a.seat + 2) % 4;
                note(seatName(a.seat) + " defends alone!");
                beginPlay();
                return;
            }
            note(seatName(a.seat) + " plays with their partner.");
            if (a.seat == (maker_ + 1) % 4) { // the other defender is asked next
                turn_ = (maker_ + 3) % 4;
                return;
            }
            beginPlay();
            return;
        case kPlay: {
            const Card c = a.args[0];
            removeCards(hand, {c});
            note(seatName(a.seat) + " plays the " + cardName(c) + ".");
            noteFollow(a.seat, c, rules());
            trick_.push_back({a.seat, c});
            if (static_cast<int>(trick_.size()) < activeCount()) {
                turn_ = nextActive(turn_);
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
            return;
        }
        }
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // Unknown: other hands, the three undealt cards, and the dealer's
        // discard (except to the dealer). The up-card is known wherever it is.
        std::vector<std::vector<Card*>> slots(6);
        for (int s = 0; s < 4; ++s) {
            if (s == seat) continue;
            for (Card& c : hands_[static_cast<size_t>(s)])
                if (!(upTaken_ && s == dealer_ && c == upCard_)) slots[static_cast<size_t>(s)].push_back(&c);
        }
        for (Card& c : kitty_)
            if (c != upCard_) slots[4].push_back(&c);
        if (discard_ != kNoCard && seat != dealer_) slots[5].push_back(&discard_);
        shuffleHidden(slots, rules(), rng);
    }

    Action normalAction(int seat, tabletop::Rng& rng) const override {
        if (phase_ == kPlaying) return {kPlay, seat, {heuristicPlay(seat, 2, rng)}};
        if (phase_ == kDiscarding) return {kDiscard, seat, {chooseDiscard(seat)}};
        return heuristicBid(seat, 2, rng);
    }
    long long handValue(int seat) const override { return lastGain_[seat % 2] - lastGain_[1 - seat % 2]; }

private:
    int scores_[2] = {0, 0}, tricks_[2] = {0, 0}, lastGain_[2] = {0, 0};
    bool alone_[4] = {false, false, false, false};
    std::vector<Card> kitty_;
    Card upCard_ = kNoCard, discard_ = kNoCard;
    bool upTaken_ = false;
    int dealer_ = 0, handNo_ = 0, trump_ = -1, maker_ = -1, sitter_ = -1, sitter2_ = -1;
    Phase phase_ = kRound1;

    int target() const {
        static const int v[] = {10, 5, 11};
        return v[std::clamp(setup_.opt(kOptTarget), 0, 2)];
    }
    bool stick() const { return setup_.opt(kOptStick) == 1; }
    bool aloneAllowed() const { return setup_.opt(kOptAlone) == 0; }
    bool defendAloneAllowed() const { return aloneAllowed() && setup_.opt(kOptDefendAlone) == 0; }
    bool partnerMustGoAlone() const { return setup_.opt(kOptPartnerAlone) == 1; }
    bool superEuchre() const { return setup_.opt(kOptSuper) == 1; }
    tricks::TrickRules rules() const { return rulesFor(trump_); }

    // In this round of bidding: the seats after the dealer up to the one
    // bidding now have passed.
    bool passed(int s) const {
        if (phase_ != kRound1 && phase_ != kRound2) return false;
        return (s - dealer_ + 7) % 4 < (turn_ - dealer_ + 7) % 4;
    }

    static bool aloneChosen(const std::vector<Pick>& sel) {
        for (const Pick& p : sel)
            if (p.kind == Pick::ButtonPick && p.zone == kAloneMark) return true;
        return false;
    }

    bool aloneOk(int seat, int alone) const {
        if (alone != 0 && alone != 1) return false;
        if (alone == 1 && !aloneAllowed()) return false;
        // Ordering up from across the table: alone, where the option says so.
        if (phase_ == kRound1 && alone == 0 && partnerMustGoAlone() && aloneAllowed() && seat == (dealer_ + 2) % 4)
            return false;
        return true;
    }

    std::vector<Card> shownHand(int seat) const {
        const int t = trump_ >= 0 ? trump_ : (phase_ == kRound1 ? suitOf(upCard_) : -1);
        auto h = hands_[static_cast<size_t>(seat)];
        // Suits alternate colour, trumps (with the left bower) at the right.
        std::stable_sort(h.begin(), h.end(), [&](Card a, Card b) {
            auto key = [&](Card c) {
                const int s = t >= 0 ? effSuit(c, t) : suitOf(c);
                static const int order[4] = {0, 1, 3, 2}; // clubs, diamonds, spades, hearts
                int pos = order[s & 3];
                if (s == t) pos = 10;
                return pos * 40 + (t >= 0 ? effPower(c, t) : rankOf(c));
            };
            return key(a) < key(b);
        });
        return h;
    }

    int activeCount() const { return 4 - (sitter_ >= 0) - (sitter2_ >= 0); }
    int nextActive(int s) const {
        do s = (s + 1) % 4;
        while (s == sitter_ || s == sitter2_);
        return s;
    }

    void startHand() {
        ++handNo_;
        dealer_ = (dealer_ + 1) % 4;
        std::vector<Card> deck = euchreDeck();
        rng_.shuffle(deck);
        hands_.assign(4, {});
        for (size_t i = 0; i < 20; ++i) hands_[(static_cast<size_t>(dealer_) + 1 + i) % 4].push_back(deck[i]);
        upCard_ = deck[20];
        kitty_.assign(deck.begin() + 21, deck.end());
        discard_ = kNoCard;
        upTaken_ = false;
        trick_.clear();
        lastTrick_.clear();
        lastWinner_ = -1;
        played_ = 0;
        voids_.assign(4, 0);
        tricks_[0] = tricks_[1] = 0;
        trump_ = -1;
        maker_ = sitter_ = sitter2_ = -1;
        for (bool& a : alone_) a = false;
        phase_ = kRound1;
        turn_ = (dealer_ + 1) % 4;
        note("Hand " + std::to_string(handNo_) + ": " + seatName(dealer_) + " deals and turns up the " +
             cardName(upCard_) + ".");
    }

    void makeTrump(int seat, int suit, bool alone) {
        trump_ = suit;
        maker_ = seat;
        if (alone) {
            alone_[seat] = true;
            sitter_ = (seat + 2) % 4;
        }
    }

    // After trumps are made (and the dealer has discarded): defenders may
    // choose to go alone, then play begins.
    void afterMaking() {
        if (defendAloneAllowed()) {
            phase_ = kDefending;
            turn_ = (maker_ + 1) % 4;
            return;
        }
        beginPlay();
    }

    void beginPlay() {
        phase_ = kPlaying;
        int defAlone = -1;
        for (int s = 0; s < 4; ++s)
            if (alone_[s] && s % 2 != maker_ % 2) defAlone = s;
        // The player on the left of a lone player leads; with two alone, the defender.
        if (alone_[maker_] && defAlone >= 0) turn_ = defAlone;
        else if (alone_[maker_]) turn_ = (maker_ + 1) % 4;
        else if (defAlone >= 0) turn_ = (defAlone + 1) % 4;
        else turn_ = (dealer_ + 1) % 4;
        if (turn_ == sitter_ || turn_ == sitter2_) turn_ = nextActive(turn_);
    }

    std::vector<Card> legalPlays(int seat) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        if (trick_.empty()) return hand;
        return tricks::mayFollow(hand, effSuit(trick_[0].second, trump_), rules());
    }

    void endHand() {
        ++handsDone_;
        const int mk = maker_ % 2, df = 1 - mk;
        const int got = tricks_[mk];
        int pts = 0, side = mk;
        std::string what;
        const std::string makers = tricks::pairName(*this, mk, mk + 2), defenders = tricks::pairName(*this, df, df + 2);
        bool defAlone = alone_[df] || alone_[df + 2];
        if (got == 5) {
            pts = alone_[maker_] ? 4 : 2;
            what = makers + " win all five tricks" + (alone_[maker_] ? " alone" : "") + " (a march): " +
                   std::to_string(pts) + " points.";
        } else if (got >= 3) {
            pts = 1;
            what = makers + " win " + std::to_string(got) + " tricks: 1 point.";
        } else {
            side = df;
            pts = defAlone || (superEuchre() && got == 0) ? 4 : 2;
            what = makers + " are euchred (" + std::to_string(got) + (got == 1 ? " trick" : " tricks") + "): " +
                   defenders + " score " + std::to_string(pts) + ".";
        }
        scores_[side] += pts;
        lastGain_[side] = pts;
        lastGain_[1 - side] = 0;
        note(what);
        std::ostringstream sum;
        sum << "End of hand " << handNo_ << "\n\n" << suitName(trump_) << " were trumps, made by " << seatName(maker_)
            << (alone_[maker_] ? " alone" : "") << ".\n" << what << "\n\nScore: " << tricks::pairName(*this, 0, 2) << " "
            << scores_[0] << ", " << tricks::pairName(*this, 1, 3) << " " << scores_[1] << ".";
        if (scores_[side] >= target()) {
            phase_ = kOver;
            sum << "\n\n" << resultText();
            note(resultText());
            notePause(sum.str());
            return;
        }
        notePause(sum.str());
        startHand();
    }

    // ---- Computer players -----------------------------------------------------

    // How good a hand is with `trump` as trumps, in rough tenths of a trick.
    static int strength(const std::vector<Card>& hand, int trump) {
        int v = 0, trumps = 0;
        int count[4] = {};
        for (Card c : hand) {
            const int s = effSuit(c, trump);
            ++count[s & 3];
            if (s == trump) {
                ++trumps;
                const int p = effPower(c, trump);
                v += p == 30 ? 30 : p == 29 ? 25 : p == kAce ? 20 : p == kKing ? 15 : p == kQueen ? 12 : 10;
            } else if (rankOf(c) == kAce) {
                v += 10;
            }
        }
        if (trumps >= 2)
            for (int s = 0; s < 4; ++s)
                if (s != trump && count[s] == 0) v += 5;
        return v;
    }

    int strengthFor(int seat, int trump) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        if (phase_ == kRound1 && seat == dealer_) {
            // The dealer would pick up the card and throw away the worst one.
            int best = 0;
            auto h = hand;
            h.push_back(upCard_);
            for (size_t i = 0; i < h.size(); ++i) {
                auto k = h;
                k.erase(k.begin() + static_cast<long>(i));
                best = std::max(best, strength(k, trump));
            }
            return best;
        }
        int v = strength(hand, trump);
        if (phase_ == kRound1) {
            const int upValue = strength({upCard_}, trump);
            v += (seat + 2) % 4 == dealer_ ? upValue / 2 : -upValue / 2; // the dealer gets the card
        }
        return v;
    }

    int bestSuit(int seat) const {
        int best = -1, bestV = -1;
        for (int s = 0; s < 4; ++s) {
            if (s == suitOf(upCard_)) continue;
            const int v = strengthFor(seat, s);
            if (v > bestV) best = s, bestV = v;
        }
        return best;
    }

    Action heuristicBid(int seat, int level, tabletop::Rng& rng) const {
        const int threshold = level <= 1 ? 55 + rng.below(30) : 68;
        auto withAlone = [&](int v) {
            const int a = level >= 2 && aloneAllowed() && v >= 105 ? 1 : 0;
            return a;
        };
        if (phase_ == kDefending) return {kDefend, seat, {0}};
        if (phase_ == kRound1) {
            const int v = strengthFor(seat, suitOf(upCard_));
            const bool forcedAlone = !aloneOk(seat, 0);
            if (v >= threshold && (!forcedAlone || v >= 105)) {
                int a = withAlone(v);
                if (!aloneOk(seat, a)) a = 1 - a;
                if (aloneOk(seat, a)) return {kOrder, seat, {a}};
            }
            return {kPass, seat, {}};
        }
        const int s = bestSuit(seat);
        const int v = strengthFor(seat, s);
        if (v >= threshold || (stick() && seat == dealer_)) return {kCall, seat, {s, withAlone(v)}};
        return {kPass, seat, {}};
    }

    Card chooseDiscard(int seat) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        int count[4] = {};
        for (Card c : hand) ++count[effSuit(c, trump_) & 3];
        Card best = hand[0];
        int bestKey = 1 << 30;
        for (Card c : hand) {
            const int s = effSuit(c, trump_);
            int key = effPower(c, trump_) * 10 + count[s & 3];
            if (s == trump_) key += 1000;
            if (rankOf(c) == kAce && s != trump_) key += 200;
            if (key < bestKey) best = c, bestKey = key;
        }
        return best;
    }

    Card heuristicPlay(int seat, int level, tabletop::Rng& rng) const {
        tricks::PlayView v;
        v.hand = &hands_[static_cast<size_t>(seat)];
        v.legal = legalPlays(seat);
        v.trick = &trick_;
        v.rules = rules();
        v.seat = seat;
        const int partner = (seat + 2) % 4;
        v.partner = partner == sitter_ || partner == sitter2_ ? -1 : partner;
        v.inTrick = activeCount();
        tricks::Mask deck = tricks::maskOf(euchreDeck()), known = 0;
        if (seat == dealer_ && discard_ != kNoCard) known |= tricks::bit(discard_);
        if (!upTaken_) known |= tricks::bit(upCard_);
        v.unseen = unseenBy(seat, deck, known);
        return tricks::choosePlay(v, +1, level, rng);
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Euchre>(s); }

} // namespace

namespace tricks {
std::unique_ptr<Match> rigEuchre(const Setup& s, const Rig& r) { return std::make_unique<Euchre>(s, r); }
std::vector<int> euchreScores(const Match& m) { return static_cast<const Euchre&>(m).scoreList(); }
} // namespace tricks

const GameInfo& euchreInfo() {
    static const GameInfo info{
        "euchre",
        "Euchre",
        "Trick-taking",
        "Partners, a short deck and the bowers.",
        4,
        4,
        4,
        false,
        {
            {"target", "Game", "The points a side needs to win.", {"10", "5", "11"}, 0},
            {"stick", "Stick the dealer", "If the first three pass in the second round, the dealer must name trumps.",
             {"Off", "On"}, 0},
            {"alone", "Going alone", "The maker may play without their partner: 4 points for all five tricks.",
             {"Allowed", "Not allowed"}, 0},
            {"defendalone", "Defending alone", "A defender may also play alone: 4 points for euchring the makers.",
             {"Allowed", "Not allowed"}, 0},
            {"partneralone", "Dealer's partner orders up", "What happens when the dealer's partner orders up.",
             {"Plays with partner", "Must go alone"}, 0},
            {"super", "Super euchre", "Makers who win no tricks at all give the defenders 4 points.", {"Off", "On"}, 0},
        },
        &create,
        16, // tutorialSeed: you bid or lead first, with a hand that shows the main moves
    };
    return info;
}

} // namespace ct
