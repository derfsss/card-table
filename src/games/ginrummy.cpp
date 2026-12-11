// Gin Rummy (docs/rules/ginrummy.md): two players draw and discard to build
// sets and runs, then knock. Options for the rules players commonly vary,
// including Oklahoma Gin.
#include <algorithm>
#include <cstdlib>
#include <sstream>

#include "cards/table.hpp"
#include "families/rummy/rummy.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using rummy::Arrangement;
using rummy::ginValue;

enum Opt { kOptVariant, kOptTarget, kOptBonus, kOptBigGin, kOptDealer };
enum ActType { kDrawStock = 0, kTakeDiscard = 1, kPass = 2, kDiscard = 3, kKnock = 4, kBigGin = 5, kLayoff = 6,
               kLayoffDone = 7, kView = 8 };
enum Phase { kOffer, kDraw, kDiscardPhase, kLayoffPhase, kOver };
enum ButtonId { kBtnPass = 1, kBtnDiscard = 2, kBtnKnock = 3, kBtnBigGin = 4, kBtnDone = 5, kBtnView = 6 };
enum ZoneId { kZStock = 1, kZDiscard = 2, kZKnockDead = 3, kZMeld = 10 };

constexpr int kViews = 3; // melds first, by suit, by rank
const char* const kViewNames[kViews] = {"melds", "suit", "rank"};

Arrangement arrange(const std::vector<Card>& hand) { return rummy::bestArrangement(hand, &ginValue); }
int deadwood(const std::vector<Card>& hand) { return arrange(hand).value; }

class GinRummy : public Match {
public:
    explicit GinRummy(const Setup& s, const rummy::TestDeal* test = nullptr) : Match(s) {
        scores_.assign(2, 0);
        boxes_.assign(2, 0);
        view_.assign(2, 0);
        dealer_ = rng_.below(2);
        if (test) {
            if (test->scores.size() == 2) scores_ = test->scores;
            dealer_ = test->dealer & 1;
            startHand(test);
        } else {
            startHand(nullptr);
        }
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<GinRummy>(*this); }

    int score(int s) const { return scores_[static_cast<size_t>(s & 1)]; }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        switch (phase_) {
        case kOffer: return {offerSeat()};
        case kDraw:
        case kDiscardPhase: return {turn_};
        case kLayoffPhase: return {1 - knocker_};
        case kOver: break;
        }
        return {};
    }

    bool isLegal(const Action& a) const override {
        if (a.seat < 0 || a.seat > 1) return false;
        const auto w = waitingOn();
        if (w.empty() || w[0] != a.seat) return false;
        const auto& hand = hands_[static_cast<size_t>(a.seat)];
        switch (a.type) {
        case kView: return a.args.size() == 1 && a.args[0] >= 0 && a.args[0] < kViews;
        case kPass: return phase_ == kOffer && a.args.empty();
        case kTakeDiscard:
            return a.args.empty() && !discard_.empty() && (phase_ == kOffer || (phase_ == kDraw && !declined_));
        case kDrawStock: return a.args.empty() && phase_ == kDraw && !stock_.empty();
        case kDiscard:
        case kKnock: {
            if (phase_ != kDiscardPhase || a.args.size() != 1) return false;
            const Card c = a.args[0];
            if (!hasCard(hand, c) || c == takenCard_) return false;
            if (a.type == kDiscard) return true;
            std::vector<Card> rest = hand;
            removeCards(rest, {c});
            return deadwood(rest) <= knockLimit();
        }
        case kBigGin:
            return phase_ == kDiscardPhase && a.args.empty() && bigGinOn() && hand.size() == 11 && deadwood(hand) == 0;
        case kLayoff: {
            if (phase_ != kLayoffPhase || a.args.size() < 2) return false;
            const int m = a.args[0];
            if (m < 0 || m >= static_cast<int>(melds_.size())) return false;
            std::vector<Card> cs(a.args.begin() + 1, a.args.end());
            if (!hasAll(hand, cs)) return false;
            std::vector<Card> u = melds_[static_cast<size_t>(m)];
            u.insert(u.end(), cs.begin(), cs.end());
            return rummy::isMeld(u);
        }
        case kLayoffDone: return phase_ == kLayoffPhase && a.args.empty();
        }
        return false;
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        const auto w = waitingOn();
        if (w.empty() || w[0] != seat) return v;
        const auto& hand = hands_[static_cast<size_t>(seat)];
        auto add = [&](const Action& a) {
            if (isLegal(a)) v.push_back(a);
        };
        switch (phase_) {
        case kOffer:
            add({kTakeDiscard, seat, {}});
            add({kPass, seat, {}});
            break;
        case kDraw:
            add({kDrawStock, seat, {}});
            add({kTakeDiscard, seat, {}});
            break;
        case kDiscardPhase:
            for (Card c : hand) {
                add({kDiscard, seat, {c}});
                add({kKnock, seat, {c}});
            }
            add({kBigGin, seat, {}});
            break;
        case kLayoffPhase:
            for (size_t m = 0; m < melds_.size(); ++m)
                for (Card c : hand) add({kLayoff, seat, {static_cast<int>(m), c}});
            add({kLayoffDone, seat, {}});
            break;
        case kOver: break;
        }
        return v;
    }

    std::vector<int> standings() const override {
        if (scores_[1] > scores_[0]) return {1, 0};
        return {0, 1};
    }

    std::string resultText() const override {
        const auto st = standings();
        return seatName(st[0]) + " wins, " + std::to_string(score(st[0])) + " to " + std::to_string(score(st[1])) + "!";
    }
    std::string resultScore(int s) const override { return countOf(score(s), "point"); }

    // The end-of-hand box shows both hands as cards.
    bool cardSummaries() const override { return true; }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        std::vector<TutorialNote> t;
        const int opp = 1 - (viewer & 1);
        t.push_back({"Welcome to Gin Rummy. The aim is to arrange your ten cards into sets (three or four of a rank, "
                     "like 7-7-7) and runs (three or more in a row in one suit, like 4-5-6 of hearts). Cards that "
                     "fit in neither are deadwood. Win hands to score points; the first to " +
                         std::to_string(target()) + " wins the game.",
                     kPointNothing});
        t.push_back({"These are your cards. Cards already in a set or run have a gold edge, and they come first. "
                     "The Sort button shows them by suit or by rank instead.",
                     kZoneHand});
        t.push_back({"Your opponent's cards, face down.", kZoneOpponent + opp});
        t.push_back({"The stock: cards face down. Drawing from here is a surprise.", kZStock});
        t.push_back({"The discard pile. Its top card is face up: take it if it fits your sets and runs. Your "
                     "opponent sees what you take!",
                     kZDiscard});
        t.push_back({"A turn: take one card (stock or discard pile), then discard one card. Knocking ends the hand: "
                     "once your deadwood adds up to " +
                         std::to_string(knockLimit()) +
                         " points or less, pick a discard and press Knock. Ace counts 1, pictures 10, others their "
                         "number. With no deadwood at all you go Gin for a bonus.",
                     kPointButtons});
        t.push_back({"After a knock both hands are shown. The other player may lay off deadwood onto the knocker's "
                     "sets and runs. Lower deadwood wins the difference.",
                     kPointNothing});
        t.push_back({"The scores and your deadwood are here.", kPointSidebar});
        t.push_back({"Every move is written here, newest at the bottom.", kPointLog});
        t.push_back({"This line always says what to do now. Rules shows the full rules at any time.", kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        const auto& hand = hands_[static_cast<size_t>(seat & 1)];
        const Arrangement a = arrange(hand);
        std::string meldText = a.melds.empty() ? "You have no sets or runs yet. "
                                               : "Your sets and runs now: " + meldList(a.melds) + ". ";
        meldText += "Your deadwood is " + std::to_string(a.value) + " point" + (a.value == 1 ? "" : "s") + ". ";
        const Card top = discard_.empty() ? kNoCard : discard_.back();
        auto fits = [&](Card c) {
            std::vector<Card> h = hand;
            h.push_back(c);
            const Arrangement b = arrange(h);
            for (const auto& m : b.melds)
                if (hasCard(m, c)) return true;
            return false;
        };
        switch (phase_) {
        case kOffer: {
            std::string t = "Before the first draw, the face-up card (" + cardName(top) + ") is offered: " +
                            (seat == dealer_ ? "your opponent said no, so now you" : "you") +
                            " may take it by clicking the discard pile, or press Pass. ";
            t += meldText;
            t += fits(top) ? "The " + cardName(top) + " would fit a set or run of yours: taking it is good."
                           : "The " + cardName(top) + " doesn't make a set or run with your cards, so Pass is usual.";
            return t;
        }
        case kDraw: {
            std::string t = "Your turn: draw a card. " + meldText;
            if (declined_) return t + "You both passed the first card, so this time you must take from the stock: click it.";
            t += "Click the discard pile to take the " + cardName(top) + ", or the stock for an unknown card. ";
            t += fits(top) ? "The " + cardName(top) + " fits your sets or runs, so it is a good take."
                           : "The " + cardName(top) + " doesn't make a set or run for you, so the stock is better "
                             "(and your opponent learns nothing).";
            if (stock_.size() <= 3) t += " The stock is nearly empty: if it gets down to two cards without a knock, the hand is a draw.";
            return t;
        }
        case kDiscardPhase: {
            std::string t = "Now discard one card: click it, then press Discard. " + meldText;
            t += "Throw away deadwood, high cards first (they cost the most), and keep cards that nearly make a set "
                 "or run. ";
            if (takenCard_ != kNoCard) t += "You may not throw back the " + cardName(takenCard_) + " you just took. ";
            int bestDw = 1 << 30;
            for (Card c : hand) {
                if (c == takenCard_) continue;
                std::vector<Card> r = hand;
                removeCards(r, {c});
                bestDw = std::min(bestDw, deadwood(r));
            }
            if (bigGinOn() && hand.size() == 11 && a.value == 0)
                t += "All eleven cards are in sets and runs: press Big Gin!";
            else if (bestDw == 0)
                t += "You can go Gin: discard your one spare card with the Knock button (it says Gin!) for a bonus.";
            else if (bestDw <= knockLimit())
                t += "You can knock: after the right discard your deadwood is " + std::to_string(bestDw) +
                     ", at most " + std::to_string(knockLimit()) +
                     ". Select that card and press Knock. Knock early to catch your opponent with high deadwood; "
                     "but if their deadwood ends up as low as yours, they win the hand (an undercut).";
            else
                t += "You can't knock yet: deadwood must be " + std::to_string(knockLimit()) + " or less after your discard.";
            return t;
        }
        case kLayoffPhase:
            return seatName(knocker_) + " knocked with " + std::to_string(knockDeadValue_) +
                   " deadwood. Now you may lay off: select deadwood cards that extend the knocker's sets or runs "
                   "(a fourth card of a set, or the next card of a run), then click that set or run. They then "
                   "don't count against you. Your deadwood now: " +
                   std::to_string(a.value) + ". Press Done when you have finished.";
        case kOver: return resultText();
        }
        return "";
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        switch (phase_) {
        case kOffer: return {wantsDiscard(seat, level) ? kTakeDiscard : kPass, seat, {}};
        case kDraw:
            if (!declined_ && !discard_.empty() && wantsDiscard(seat, level)) return {kTakeDiscard, seat, {}};
            return {kDrawStock, seat, {}};
        case kDiscardPhase: {
            if (bigGinOn() && hand.size() == 11 && deadwood(hand) == 0) return {kBigGin, seat, {}};
            const Card c = chooseDiscard(seat, level, rng);
            std::vector<Card> rest = hand;
            removeCards(rest, {c});
            const int dw = deadwood(rest);
            if (dw <= knockLimit() && wantsKnock(dw, level)) return {kKnock, seat, {c}};
            return {kDiscard, seat, {c}};
        }
        case kLayoffPhase: return chooseLayoff(seat);
        case kOver: break;
        }
        return {};
    }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc;
        const bool seated = viewer == 0 || viewer == 1;
        const int me = seated ? viewer : 0;
        std::vector<int> counts(2);
        std::vector<std::string> line2(2);
        for (int s = 0; s < 2; ++s) {
            counts[static_cast<size_t>(s)] = static_cast<int>(hands_[static_cast<size_t>(s)].size());
            line2[static_cast<size_t>(s)] = "Score " + std::to_string(score(s)) + (s == dealer_ ? "   (dealer)" : "");
        }
        addTable(sc, viewer, 2, counts, line2, waitingOn());
        // After a knock the other player's hand is face up.
        if (phase_ == kLayoffPhase)
            for (Zone& z : sc.zones)
                if (z.id == kZoneOpponent + (1 - me) && 1 - me == 1 - knocker_) {
                    const auto shown = sortedHand(hands_[static_cast<size_t>(1 - me)], 14);
                    z.cards.clear();
                    for (Card c : shown) z.cards.push_back(SceneCard{c, true});
                    z.w = 360;
                    z.x = kScreenW / 2 - 180;
                }

        // Stock and discard pile, side by side in the middle.
        Zone st;
        st.id = kZStock;
        st.lay = Lay::Pile;
        st.x = kScreenW / 2 - kCardW - 20;
        st.y = 190;
        st.label = "Stock";
        st.showEmpty = true;
        if (!stock_.empty()) st.cards.push_back(SceneCard{kNoCard, false});
        st.count = static_cast<int>(stock_.size());
        st.target = true;
        sc.zones.push_back(st);
        Zone dz;
        dz.id = kZDiscard;
        dz.lay = Lay::Pile;
        dz.x = kScreenW / 2 + 20;
        dz.y = 190;
        dz.label = "Discards";
        dz.showEmpty = true;
        dz.target = true;
        for (Card c : discard_) dz.cards.push_back(SceneCard{c, true});
        sc.zones.push_back(dz);

        // The knocker's melds and deadwood.
        if (phase_ == kLayoffPhase) {
            std::vector<int> cnt;
            for (const auto& m : melds_) cnt.push_back(static_cast<int>(m.size()));
            cnt.push_back(static_cast<int>(knockDead_.size()));
            std::vector<bool> pile(cnt.size(), false);
            std::vector<rummy::Placed> at;
            const float scale = rummy::packMelds(cnt, pile, 260, 330, 760, 160, at, 0.7f, 0.35f, 20);
            for (size_t i = 0; i < melds_.size(); ++i) {
                Zone z = rummy::meldZone(kZMeld + static_cast<int>(i), melds_[i], at[i], scale);
                z.target = true;
                for (SceneCard& c : z.cards) c.glow = hasCard(laidOff_, c.card);
                if (i == 0) z.label = seatName(knocker_) + "'s melds";
                sc.zones.push_back(z);
            }
            if (!knockDead_.empty()) {
                Zone z = rummy::meldZone(kZKnockDead, knockDead_, at.back(), scale);
                z.label = "Deadwood " + std::to_string(knockDeadValue_);
                for (SceneCard& c : z.cards) c.dim = true;
                sc.zones.push_back(z);
            }
        }

        if (seated) {
            const auto shown = shownHand(me);
            const Arrangement a = arrange(hands_[static_cast<size_t>(me)]);
            std::function<bool(Card)> playable;
            if (phase_ == kDiscardPhase && me == turn_ && takenCard_ != kNoCard) {
                const Card t = takenCard_;
                playable = [t](Card c) { return c != t; };
            }
            Zone hz = handZone(shown, playable, sel);
            // Melds in green; the card just drawn (until the discard) in white.
            const auto& own = hands_[static_cast<size_t>(me)];
            const Card drawn = phase_ == kDiscardPhase && me == turn_
                                   ? (takenCard_ != kNoCard ? takenCard_ : own.empty() ? kNoCard : own.back())
                                   : kNoCard;
            for (SceneCard& c : hz.cards) {
                for (const auto& m : a.melds)
                    if (hasCard(m, c.card)) c.meld = true;
                c.fresh = c.card == drawn;
            }
            sc.zones.push_back(hz);
        }

        const bool myTurn = seated && !waitingOn().empty() && waitingOn()[0] == me;
        const std::vector<Card> chosen = seated ? selectedCards(sel, kZoneHand, shownHand(me)) : std::vector<Card>{};
        switch (phase_) {
        case kOffer:
            if (myTurn) {
                sc.prompt = "Take the " + cardName(discard_.back()) + " (click it), or Pass.";
                sc.buttons.push_back({kBtnPass, "Pass"});
            } else {
                sc.prompt = seatName(offerSeat()) + " may take the first face-up card.";
            }
            break;
        case kDraw:
            if (myTurn) sc.prompt = declined_ ? "Draw from the stock." : "Draw: click the stock or the discard pile.";
            else sc.prompt = "Waiting for " + seatName(turn_) + " to draw.";
            break;
        case kDiscardPhase:
            if (myTurn) {
                // Name the card just drawn from the stock (the last one in the
                // hand), shown to its owner only: it is sorted in with the rest.
                const auto& h = hands_[static_cast<size_t>(me)];
                if (takenCard_ == kNoCard && !h.empty())
                    sc.prompt = "You drew the " + cardName(h.back()) + ". Choose a card, then Discard or Knock.";
                else
                    sc.prompt = "Choose a card, then Discard or Knock.";
                bool canKnock = false, gin = false;
                if (chosen.size() == 1) {
                    const Action k{kKnock, me, {chosen[0]}};
                    canKnock = isLegal(k);
                    if (canKnock) {
                        std::vector<Card> r = hands_[static_cast<size_t>(me)];
                        removeCards(r, chosen);
                        gin = deadwood(r) == 0;
                    }
                }
                sc.buttons.push_back({kBtnDiscard, "Discard", chosen.size() == 1 && chosen[0] != takenCard_});
                sc.buttons.push_back({kBtnKnock, gin ? "Gin!" : "Knock", canKnock});
                if (isLegal({kBigGin, me, {}})) sc.buttons.push_back({kBtnBigGin, "Big Gin!"});
            } else {
                sc.prompt = "Waiting for " + seatName(turn_) + " to discard.";
            }
            break;
        case kLayoffPhase:
            if (myTurn) {
                sc.prompt = seatName(knocker_) + " knocked. Lay off: choose cards, click a meld. Then Done.";
                sc.buttons.push_back({kBtnDone, "Done"});
            } else {
                sc.prompt = seatName(knocker_) + " knocked; " + seatName(1 - knocker_) + " is laying off.";
            }
            break;
        case kOver: sc.prompt = resultText(); break;
        }
        if (myTurn) sc.buttons.push_back({kBtnView, std::string("Sort: ") + kViewNames[view_[static_cast<size_t>(me)]]});

        sc.sidebar.push_back("Hand " + std::to_string(handNo_) + "   (game to " + std::to_string(target()) + ")");
        sc.sidebar.push_back("Knock with " + std::to_string(knockLimit()) + " or less" +
                             (oklahoma() && suitOf(upcard_) == kSpades ? "  (spades: double)" : ""));
        // After a knock the knocker's hand is on the table: their deadwood is
        // the knock's (also on the table kept behind the end-of-hand box).
        if (seated)
            sc.sidebar.push_back("Your deadwood: " + std::to_string(me == knocker_ ? knockDeadValue_
                                                                                   : deadwood(hands_[static_cast<size_t>(me)])));
        sc.sidebar.push_back("");
        for (int s : standings())
            sc.sidebar.push_back(seatName(s) + ": " + std::to_string(score(s)) + "   (hands won " +
                                 std::to_string(boxes_[static_cast<size_t>(s)]) + ")");
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer < 0 || viewer > 1) return r;
        const auto w = waitingOn();
        if (w.empty() || w[0] != viewer) return r;
        auto act = [&](const Action& a) {
            if (isLegal(a)) {
                r.act = true;
                r.action = a;
                sel.clear();
            }
        };
        const auto shown = shownHand(viewer);
        const auto chosen = selectedCards(sel, kZoneHand, shown);
        if (p.kind == Pick::ButtonPick) {
            switch (p.button) {
            case kBtnPass: act({kPass, viewer, {}}); break;
            case kBtnDiscard:
                if (chosen.size() == 1) act({kDiscard, viewer, {chosen[0]}});
                break;
            case kBtnKnock:
                if (chosen.size() == 1) act({kKnock, viewer, {chosen[0]}});
                break;
            case kBtnBigGin: act({kBigGin, viewer, {}}); break;
            case kBtnDone: act({kLayoffDone, viewer, {}}); break;
            case kBtnView: {
                const Action a{kView, viewer, {(view_[static_cast<size_t>(viewer)] + 1) % kViews}};
                if (isLegal(a)) r.act = true, r.action = a; // keeps nothing selected: the order changes
                sel.clear();
                break;
            }
            }
            return r;
        }
        if (p.zone == kZStock) {
            if (phase_ == kDraw) act({kDrawStock, viewer, {}});
            return r;
        }
        if (p.zone == kZDiscard) {
            act({kTakeDiscard, viewer, {}});
            return r;
        }
        if (p.zone == kZoneHand && p.kind == Pick::CardPick && p.index >= 0 && p.index < static_cast<int>(shown.size())) {
            if (phase_ == kDiscardPhase) {
                if (shown[static_cast<size_t>(p.index)] != takenCard_) toggle(sel, p, 1);
            } else if (phase_ == kLayoffPhase) {
                toggle(sel, p, 10);
            }
            return r;
        }
        if (p.zone >= kZMeld && p.zone < kZMeld + static_cast<int>(melds_.size()) && phase_ == kLayoffPhase &&
            !chosen.empty()) {
            Action a{kLayoff, viewer, {p.zone - kZMeld}};
            a.args.insert(a.args.end(), chosen.begin(), chosen.end());
            act(a);
        }
        return r;
    }

protected:
    void doApply(const Action& a) override {
        auto& hand = hands_[static_cast<size_t>(a.seat)];
        auto& known = known_[static_cast<size_t>(a.seat)];
        switch (a.type) {
        case kView: view_[static_cast<size_t>(a.seat)] = a.args[0]; return;
        case kPass:
            say(seatName(a.seat) + " passes the " + cardName(discard_.back()) + ".");
            if (offerStage_ == 0) {
                offerStage_ = 1;
            } else {
                phase_ = kDraw;
                turn_ = 1 - dealer_;
                declined_ = true;
            }
            return;
        case kTakeDiscard: {
            const Card c = discard_.back();
            discard_.pop_back();
            hand.push_back(c);
            known.push_back(c);
            takenCard_ = c;
            turn_ = a.seat;
            phase_ = kDiscardPhase;
            say(seatName(a.seat) + " takes the " + cardName(c) + ".");
            return;
        }
        case kDrawStock: {
            const Card c = stock_.back();
            stock_.pop_back();
            hand.push_back(c);
            takenCard_ = kNoCard;
            declined_ = false;
            phase_ = kDiscardPhase;
            say(seatName(a.seat) + " draws from the stock.");
            say("Drawn: the " + cardName(c) + ".", a.seat); // only the player sees which card
            return;
        }
        case kDiscard: {
            const Card c = a.args[0];
            removeCards(hand, {c});
            removeCards(known, {c});
            discard_.push_back(c);
            takenCard_ = kNoCard;
            say(seatName(a.seat) + " discards the " + cardName(c) + ".");
            if (stock_.size() <= 2) {
                say("Only two cards are left in the stock: the hand is a draw.");
                pause("Hand " + std::to_string(handNo_) +
                      ": only two cards are left in the stock and nobody knocked.\n\nThe hand is a draw: nobody "
                      "scores, and " + seatName(dealer_) + " deals again.");
                startHand(nullptr);
                return;
            }
            turn_ = 1 - a.seat;
            phase_ = kDraw;
            return;
        }
        case kKnock:
        case kBigGin: {
            knocker_ = a.seat;
            if (a.type == kKnock) {
                const Card c = a.args[0];
                removeCards(hand, {c});
                discard_.push_back(c);
            }
            const Arrangement ar = arrange(hand);
            melds_ = ar.melds;
            knockDead_ = ar.deadwood;
            knockDeadValue_ = ar.value;
            laidOff_.clear();
            hand.clear();
            known.clear();
            known_[static_cast<size_t>(1 - a.seat)] = hands_[static_cast<size_t>(1 - a.seat)]; // shown now
            bigGin_ = a.type == kBigGin;
            gin_ = knockDeadValue_ == 0;
            say(seatName(a.seat) + (bigGin_ ? " goes Big Gin!" : gin_ ? " goes Gin!" : " knocks with " + std::to_string(knockDeadValue_) + " deadwood."));
            if (gin_) {
                // Shown like a knock (both hands face up) for the box and the
                // table behind it; nothing to lay off on Gin.
                phase_ = kLayoffPhase;
                endHand();
                return;
            }
            phase_ = kLayoffPhase;
            return;
        }
        case kLayoff: {
            const int m = a.args[0];
            std::vector<Card> cs(a.args.begin() + 1, a.args.end());
            removeCards(hand, cs);
            auto& meld = melds_[static_cast<size_t>(m)];
            meld.insert(meld.end(), cs.begin(), cs.end());
            meld = rummy::meldOrder(meld);
            laidOff_.insert(laidOff_.end(), cs.begin(), cs.end());
            say(seatName(a.seat) + " lays off the " + rummy::listCards(cs) + ".");
            return;
        }
        case kLayoffDone: endHand(); return;
        }
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        const int o = 1 - (seat & 1);
        std::vector<Card*> slots;
        if (phase_ != kLayoffPhase) {
            std::vector<Card> known = known_[static_cast<size_t>(o)];
            for (Card& c : hands_[static_cast<size_t>(o)]) {
                auto it = std::find(known.begin(), known.end(), c);
                if (it != known.end()) known.erase(it);
                else slots.push_back(&c);
            }
        }
        for (Card& c : stock_) slots.push_back(&c);
        shuffleSlots(slots, rng);
    }

private:
    // ---- State --------------------------------------------------------------
    std::vector<std::vector<Card>> hands_{2}, known_{2}, melds_;
    std::vector<Card> stock_, discard_, knockDead_, laidOff_;
    std::vector<int> scores_, boxes_, view_;
    Phase phase_ = kOffer;
    int handNo_ = 0, dealer_ = 0, turn_ = 0, offerStage_ = 0, knocker_ = -1, knockDeadValue_ = 0;
    Card upcard_ = kNoCard, takenCard_ = kNoCard;
    bool declined_ = false, gin_ = false, bigGin_ = false;

    bool oklahoma() const { return setup_.opt(kOptVariant) == 1; }
    bool bigGinOn() const { return setup_.opt(kOptBigGin) == 1; }
    int target() const {
        switch (setup_.opt(kOptTarget)) {
        case 1: return 50;
        case 2: return 250;
        default: return oklahoma() ? 150 : 100;
        }
    }
    int knockLimit() const { return oklahoma() ? ginValue(upcard_) : 10; }
    int ginBonus() const { return setup_.opt(kOptBonus) == 0 ? 20 : 25; }
    int undercutBonus() const {
        static const int v[] = {10, 20, 25};
        return v[std::clamp(setup_.opt(kOptBonus), 0, 2)];
    }
    int boxValue() const { return setup_.opt(kOptBonus) == 2 ? 25 : 20; }
    int offerSeat() const { return offerStage_ == 0 ? 1 - dealer_ : dealer_; }

    std::vector<Card> shownHand(int s) const {
        const auto& h = hands_[static_cast<size_t>(s)];
        switch (view_[static_cast<size_t>(s)]) {
        case 1: return sortedHand(h, 1);
        case 2: return rummy::sortedByRank(h, false);
        default: break;
        }
        const Arrangement a = arrange(h);
        std::vector<Card> v;
        for (const auto& m : a.melds) v.insert(v.end(), m.begin(), m.end());
        v.insert(v.end(), a.deadwood.begin(), a.deadwood.end());
        return v;
    }

    static std::string meldList(const std::vector<std::vector<Card>>& ms) {
        // In words: "four Aces; the 2 to 5 of Clubs".
        std::string s;
        for (size_t i = 0; i < ms.size(); ++i) {
            const bool run = rummy::isRun(ms[i]);
            std::vector<int> as;
            for (Card c : ms[i]) as.push_back(run ? lowRank(c) : rankOf(c));
            s += (i ? "; " : "") + rummy::meldWords(ms[i], run, as);
        }
        return s;
    }

    void startHand(const rummy::TestDeal* test) {
        ++handNo_;
        hands_.assign(2, {});
        known_.assign(2, {});
        melds_.clear();
        knockDead_.clear();
        laidOff_.clear();
        knocker_ = -1;
        knockDeadValue_ = 0;
        gin_ = bigGin_ = false;
        takenCard_ = kNoCard;
        declined_ = false;
        offerStage_ = 0;
        if (test) {
            for (size_t s = 0; s < 2 && s < test->hands.size(); ++s) hands_[s] = test->hands[s];
            discard_ = test->discard;
            stock_ = test->stock;
        } else {
            std::vector<Card> deck = makeDeck();
            rng_.shuffle(deck);
            for (int i = 0; i < 20; ++i) hands_[static_cast<size_t>((dealer_ + 1 + i) % 2)].push_back(deck[static_cast<size_t>(i)]);
            discard_ = {deck[20]};
            stock_.assign(deck.begin() + 21, deck.end());
        }
        upcard_ = discard_.empty() ? kNoCard : discard_.back();
        phase_ = kOffer;
        turn_ = 1 - dealer_;
        say("Hand " + std::to_string(handNo_) + ": " + seatName(dealer_) + " deals. The face-up card is the " +
            cardName(upcard_) + ".");
        if (oklahoma())
            say("Oklahoma: knock with " + std::to_string(knockLimit()) + " or less" +
                (suitOf(upcard_) == kSpades ? "; spades, so this hand scores double." : "."));
    }

    void endHand() {
        const int k = knocker_, d = 1 - k;
        const Arrangement def = arrange(hands_[static_cast<size_t>(d)]);
        const int dw = def.value;
        int winner = k, pts = 0;
        std::ostringstream head, sum;
        head << "End of hand " << handNo_ << "\n\n";
        head << seatName(k) << (bigGin_ ? " went Big Gin" : gin_ ? " went Gin" : " knocked with " + std::to_string(knockDeadValue_) + " deadwood")
             << ". " << seatName(d) << " has " << dw << " deadwood";
        if (!laidOff_.empty()) head << " after laying off " << countOf(static_cast<long long>(laidOff_.size()), "card");
        head << ". Sets and runs have a gold edge; the rest is deadwood.";
        // Both hands as cards: sets and runs lit, then the deadwood.
        auto flat = [](const std::vector<std::vector<Card>>& ms) {
            std::vector<Card> v;
            for (const auto& m : ms) v.insert(v.end(), m.begin(), m.end());
            return v;
        };
        std::vector<PauseRow> rows(2);
        rows[0] = {seatName(k), flat(melds_), knockDead_,
                   bigGin_ ? "Big Gin" : gin_ ? "Gin" : "deadwood " + std::to_string(knockDeadValue_)};
        rows[1] = {seatName(d), flat(def.melds), def.deadwood, "deadwood " + std::to_string(dw)};
        if (bigGin_) {
            pts = 31 + dw;
            sum << seatName(k) << " scores 31 for Big Gin + " << dw << " = " << pts;
        } else if (gin_) {
            pts = ginBonus() + dw;
            sum << seatName(k) << " scores " << ginBonus() << " for Gin + " << dw << " = " << pts;
        } else if (knockDeadValue_ < dw) {
            pts = dw - knockDeadValue_;
            sum << seatName(k) << " scores the difference: " << pts;
        } else {
            winner = d;
            pts = knockDeadValue_ - dw + undercutBonus();
            sum << "Undercut! " << seatName(d) << " scores the difference " << knockDeadValue_ - dw << " + "
                << undercutBonus() << " = " << pts;
        }
        if (oklahoma() && suitOf(upcard_) == kSpades) {
            pts *= 2;
            sum << ", doubled for spades: " << pts;
        }
        sum << ".\n\n";
        rows[winner == k ? 0 : 1].win = true;
        say(seatName(winner) + " scores " + std::to_string(pts) + ".");
        scores_[static_cast<size_t>(winner)] += pts;
        ++boxes_[static_cast<size_t>(winner)];
        for (int s = 0; s < 2; ++s) sum << seatName(s) << ":  " << score(s) << "\n";
        const int mode = setup_.opt(kOptDealer);
        if (mode == 0) dealer_ = winner;
        else if (mode == 1) dealer_ = 1 - winner;
        else dealer_ = 1 - dealer_;
        if (score(winner) >= target()) {
            phase_ = kOver;
            const int loser = 1 - winner;
            const int game = score(loser) == 0 ? 200 : 100;
            const int total = score(winner) + game + boxValue() * boxes_[static_cast<size_t>(winner)];
            const int lossTotal = score(loser) + boxValue() * boxes_[static_cast<size_t>(loser)];
            sum << "\n" << resultText() << "\nWith the game bonus (" << game << ") and " << boxValue()
                << " for each hand won: " << seatName(winner) << " " << total << ", " << seatName(loser) << " "
                << lossTotal << ". " << seatName(winner) << " wins by " << total - lossTotal << ".";
            say(resultText());
            pause(head.str(), rows, sum.str());
            return;
        }
        pause(head.str(), rows, sum.str());
        startHand(nullptr);
    }

    // ---- Computer players ---------------------------------------------------

    // How useful the unmatched cards are: pairs and near-runs that one more
    // card would make into a meld (cards known dead count less for the Expert).
    int potential(const Arrangement& a, int seat, int level) const {
        int p = 0;
        const auto& dw = a.deadwood;
        for (size_t i = 0; i < dw.size(); ++i)
            for (size_t j = i + 1; j < dw.size(); ++j) {
                const Card x = dw[i], y = dw[j];
                int need = 0;
                if (rankOf(x) == rankOf(y)) need = 2; // two cards could complete
                else if (suitOf(x) == suitOf(y) && std::abs(lowRank(x) - lowRank(y)) <= 2)
                    need = std::abs(lowRank(x) - lowRank(y)) == 1 ? 2 : 1;
                if (!need) continue;
                if (level >= 3) need = liveOuts(x, y, seat);
                p += need;
            }
        // Cards that would extend a meld already made.
        for (const auto& m : a.melds) p += static_cast<int>(m.size()) >= 3 ? 1 : 0;
        return p;
    }

    // Cards that would complete the pair x,y that have not been seen.
    int liveOuts(Card x, Card y, int seat) const {
        std::vector<Card> outs;
        if (rankOf(x) == rankOf(y)) {
            for (int su = 0; su < 4; ++su)
                if (su != suitOf(x) && su != suitOf(y)) outs.push_back(makeCard(su, rankOf(x)));
        } else {
            const int lo = std::min(lowRank(x), lowRank(y)), hi = std::max(lowRank(x), lowRank(y));
            auto cardAt = [&](int r) { return r < 1 || r > 13 ? kNoCard : makeCard(suitOf(x), r == 1 ? kAce : r); };
            if (hi - lo == 1) outs = {cardAt(lo - 1), cardAt(hi + 1)};
            else outs = {cardAt(lo + 1)};
        }
        int live = 0;
        for (Card c : outs)
            if (c != kNoCard && !hasCard(discard_, c) && !hasCard(hands_[static_cast<size_t>(seat)], c)) ++live;
        return live;
    }

    // Would the opponent want this card? (They took cards from the pile we can see.)
    int danger(Card c, int seat) const {
        const auto& theirs = known_[static_cast<size_t>(1 - seat)];
        int d = 0;
        for (Card k : theirs) {
            if (rankOf(k) == rankOf(c)) d += 3;
            else if (suitOf(k) == suitOf(c) && std::abs(lowRank(k) - lowRank(c)) <= 2) d += 2;
        }
        // Cards next to ones they threw away are safer.
        for (Card k : discard_)
            if (rankOf(k) == rankOf(c)) d -= 1;
        return d;
    }

    bool wantsDiscard(int seat, int level) const {
        if (discard_.empty()) return false;
        const Card t = discard_.back();
        std::vector<Card> h = hands_[static_cast<size_t>(seat)];
        const int before = deadwood(h);
        h.push_back(t);
        const Arrangement a = arrange(h);
        bool inMeld = false;
        for (const auto& m : a.melds) inMeld = inMeld || hasCard(m, t);
        if (inMeld) return true;
        if (level <= 1) return false;
        // A low card that will leave less deadwood after the best discard.
        int best = 1 << 30;
        for (Card c : h) {
            if (c == t) continue;
            std::vector<Card> r = h;
            removeCards(r, {c});
            best = std::min(best, deadwood(r));
        }
        return level >= 3 && ginValue(t) <= 2 && best < before;
    }

    Card chooseDiscard(int seat, int level, tabletop::Rng& rng) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        if (level <= 1) {
            // The Beginner throws an unmatched card: usually the highest, sometimes any.
            const Arrangement a = arrange(hand);
            std::vector<Card> dw;
            for (Card c : a.deadwood)
                if (c != takenCard_) dw.push_back(c);
            if (dw.empty())
                for (Card c : hand)
                    if (c != takenCard_) dw.push_back(c);
            if (rng.below(3) == 0) return dw[static_cast<size_t>(rng.below(static_cast<int>(dw.size())))];
            return *std::max_element(dw.begin(), dw.end(), [](Card x, Card y) { return ginValue(x) < ginValue(y); });
        }
        Card best = kNoCard;
        int bestScore = 1 << 30;
        for (Card c : hand) {
            if (c == takenCard_) continue;
            std::vector<Card> r = hand;
            removeCards(r, {c});
            const Arrangement a = arrange(r);
            int sc = a.value * 10 - potential(a, seat, level) * (level >= 3 ? 4 : 3);
            if (level >= 3) sc += danger(c, seat) * 4;
            if (sc < bestScore) bestScore = sc, best = c;
        }
        return best;
    }

    bool wantsKnock(int dw, int level) const {
        if (dw == 0 || level <= 2) return true;
        // The Expert keeps going for Gin with very little deadwood early on,
        // when an undercut is likely (the opponent has taken many discards).
        const int theirs = static_cast<int>(known_[static_cast<size_t>(1 - turn_)].size());
        if (stock_.size() > 22 && dw <= 2 && theirs >= 2) return false;
        return true;
    }

    Action chooseLayoff(int seat) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        const int now = deadwood(hand);
        int best = now;
        Action act{kLayoffDone, seat, {}};
        for (size_t m = 0; m < melds_.size(); ++m)
            for (Card c : hand) {
                const Action a{kLayoff, seat, {static_cast<int>(m), c}};
                if (!isLegal(a)) continue;
                std::vector<Card> r = hand;
                removeCards(r, {c});
                const int dw = deadwood(r);
                if (dw < best) best = dw, act = a;
            }
        return act;
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<GinRummy>(s); }

} // namespace

namespace rummy {
std::unique_ptr<Match> makeGinRummyTest(const Setup& s, const TestDeal& d) { return std::make_unique<GinRummy>(s, &d); }
int ginTestScore(const Match& m, int seat) {
    const auto* g = dynamic_cast<const GinRummy*>(&m);
    return g ? g->score(seat) : 0;
}
} // namespace rummy

const GameInfo& ginRummyInfo() {
    static const GameInfo info{
        "ginrummy",
        "Gin Rummy",
        "Rummy",
        "Two players form sets and runs and knock.",
        2,
        2,
        2,
        false,
        {
            {"variant", "Game", "Oklahoma: the first face-up card sets the knock limit, and a spade doubles the hand.",
             {"Standard (knock with 10)", "Oklahoma Gin"}, 0},
            {"target", "Game length", "The score that wins the game.", {"100 (Oklahoma 150)", "50", "250"}, 0},
            {"bonus", "Bonuses", "Points for going Gin, for an undercut, and for each hand won at the end.",
             {"Gin 20, undercut 10, hands 20", "Gin 25, undercut 20, hands 20", "Gin 25, undercut 25, hands 25"}, 0},
            {"biggin", "Big Gin", "All eleven cards in sets and runs after drawing: 31 points plus deadwood.",
             {"Off", "On"}, 0},
            {"dealer", "Next dealer", "Who deals the next hand.", {"Winner of the hand", "Loser of the hand", "Take turns"},
             0},
        },
        &create,
        193, // the first face-up card makes a meld for you
    };
    return info;
}

} // namespace ct
