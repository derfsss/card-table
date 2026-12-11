// Crazy Eights (docs/rules/crazyeights.md): 2-6 players, match the suit or
// rank of the top discard; eights are wild and name the next suit. The
// "Derf's Choice" special cards make Jacks wild instead: Aces reverse, Twos
// and Fours make the next player pick up (they add up), Sevens skip, Eights
// give another go, and nobody goes out on one of those cards.
#include <algorithm>
#include <sstream>

#include "cards/table.hpp"
#include "families/shedding/shedding.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using shedding::listCards;

enum Opt { kOptDrawing, kOptSpecial, kOptEmpty, kOptLength };
enum DrawRule { kDrawAnyTime = 0, kDrawThenPlay = 1, kDrawUntil = 2 };
enum ActType { kPlay = 0, kDraw = 1, kPass = 2, kNominate = 3 };
enum Phase { kPlaying, kNominating, kOver };
enum ZoneId { kZoneStock = 1, kZoneDiscard = 2 };
enum ButtonId { kBtnDraw = 1, kBtnPass = 2, kBtnSuit = 10 }; // kBtnSuit + suit

constexpr int kEight = 8;
enum Special { kEightsOnly = 0, kPagat = 1, kDerf = 2 };

// The wild card scores 50.
int penalty(Card c, int wild) {
    const int r = rankOf(c);
    if (r == wild) return 50;
    if (r >= kJack && r <= kKing) return 10;
    if (r == kAce) return 1;
    return r;
}

class CrazyEights : public Match {
public:
    explicit CrazyEights(const Setup& s) : Match(s) {
        scores_.assign(static_cast<size_t>(seats()), 0);
        startHand();
    }
    CrazyEights(const Setup& s, const shedding::Position& p) : Match(s) {
        const int n = seats();
        scores_ = p.scores.empty() ? std::vector<int>(static_cast<size_t>(n), 0) : p.scores;
        handNo_ = 1;
        dealer_ = (p.turn + n - 1) % n;
        hands_ = p.hands;
        hands_.resize(static_cast<size_t>(n));
        stock_ = p.stock;
        discard_ = p.pile;
        suit_ = p.suit >= 0 ? p.suit : suitOf(discard_.back());
        turn_ = p.turn;
        phase_ = kPlaying;
        voids_.assign(static_cast<size_t>(n), 0);
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<CrazyEights>(*this); }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        switch (phase_) {
        case kPlaying: return {turn_};
        case kNominating: return {dealer_};
        case kOver: break;
        }
        return {};
    }

    bool isLegal(const Action& a) const override {
        if (a.seat < 0 || a.seat >= seats()) return false;
        if (phase_ == kNominating)
            return a.type == kNominate && a.seat == dealer_ && a.args.size() == 1 && a.args[0] >= 0 && a.args[0] < 4;
        if (phase_ != kPlaying || a.seat != turn_) return false;
        switch (a.type) {
        case kPlay: {
            if (a.args.empty() || a.args.size() > 2) return false;
            const Card c = a.args[0];
            if (!hasCard(playable(a.seat), c)) return false;
            if (rankOf(c) == wild()) return a.args.size() == 2 && a.args[1] >= 0 && a.args[1] < 4;
            return a.args.size() == 1;
        }
        case kDraw: return a.args.empty() && mayDraw(a.seat);
        case kPass: return a.args.empty() && mayPass(a.seat);
        }
        return false;
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (phase_ == kNominating && seat == dealer_) {
            for (int s = 0; s < 4; ++s) v.push_back({kNominate, seat, {s}});
            return v;
        }
        if (phase_ != kPlaying || seat != turn_) return v;
        for (Card c : playable(seat)) {
            if (rankOf(c) == wild())
                for (int s = 0; s < 4; ++s) v.push_back({kPlay, seat, {c, s}});
            else
                v.push_back({kPlay, seat, {c}});
        }
        if (mayDraw(seat)) v.push_back({kDraw, seat, {}});
        if (mayPass(seat)) v.push_back({kPass, seat, {}});
        return v;
    }

    std::vector<int> standings() const override {
        std::vector<int> order(static_cast<size_t>(seats()));
        for (int s = 0; s < seats(); ++s) order[static_cast<size_t>(s)] = s;
        if (oneHand()) {
            std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
                if ((a == outSeat_) != (b == outSeat_)) return a == outSeat_;
                return handPenalty(a) < handPenalty(b);
            });
        } else {
            std::stable_sort(order.begin(), order.end(),
                             [&](int a, int b) { return scores_[static_cast<size_t>(a)] < scores_[static_cast<size_t>(b)]; });
        }
        return order;
    }

    std::string resultText() const override {
        const int w = standings()[0];
        if (!oneHand()) {
            // Who ended the game by passing the target, then the winner.
            std::vector<std::string> over;
            for (int s = 0; s < seats(); ++s)
                if (scores_[static_cast<size_t>(s)] >= limit()) over.push_back(seatName(s));
            std::string t;
            for (size_t i = 0; i < over.size(); ++i) t += (i ? (i + 1 == over.size() ? " and " : ", ") : "") + over[i];
            if (!t.empty()) t += " reached " + std::to_string(limit()) + ": ";
            return t + seatName(w) + " wins with the fewest penalty points (" +
                   std::to_string(scores_[static_cast<size_t>(w)]) + ").";
        }
        if (w == outSeat_) return seatName(w) + " goes out and wins!";
        return seatName(w) + " wins with the fewest penalty points!";
    }

    std::string resultScore(int s) const override {
        return countOf(oneHand() ? handPenalty(s) : scores_[static_cast<size_t>(s)], "penalty point");
    }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int n = seats();
        std::vector<TutorialNote> t;
        const std::string w = wildWord();
        t.push_back({"Welcome to Crazy Eights" + std::string(derf() ? ", played with Derf's Choice" : "") +
                         ". The aim is to be the first to get rid of all your cards. Everyone else then scores "
                         "penalty points for the cards they still hold: " +
                         (derf() ? "50 for a Jack, 40 for a Four, 20 for a Two, 10 for an Ace, Seven, Eight, King "
                                   "or Queen, and the number on the others."
                                 : "50 for an eight, 10 for a picture card, and the number on the others (an Ace is 1)."),
                     kPointNothing});
        t.push_back({"These are your cards. Only you can see them.", kZoneHand});
        t.push_back({"The other players sit around the table. You see how many cards they hold, not what they are.",
                     kZoneOpponent + (viewer + 1) % n});
        t.push_back({"This is the discard pile. On your turn you play one card on it that matches the top card's "
                     "SUIT or its RANK: on the 7 of Hearts you may play any heart, or any 7.",
                     kZoneDiscard});
        t.push_back({w + "s are wild: you may play a" + (derf() ? " Jack" : "n eight") +
                         " on anything, and then you name the suit the next player must play. Save them for when "
                         "you are stuck!",
                     kZoneHand});
        if (derf())
            t.push_back({"This is the stock. When you can't play, you draw from it (click it or press Draw) until "
                         "you can.",
                         kZoneStock});
        else
            t.push_back({"This is the stock. Instead of playing, you may draw one card from it (click it or press "
                         "Draw); that ends your turn.",
                         kZoneStock});
        if (derf())
            t.push_back({"Derf's Choice: an Ace turns the direction round, a Two makes the next player pick up two "
                         "and a Four pick up four, unless they play a Two or Four on it (a Two only on a Two; a "
                         "Four on a Four, or on a Two of its own suit) - "
                         "the cards add up. A Seven makes the next player miss a turn, and an Eight gives you "
                         "another go. You can't go out on any of these cards, or on a Jack.",
                         kPointNothing});
        else if (specials())
            t.push_back({"Special cards are on: a Queen makes the next player miss a turn, an Ace turns the "
                         "direction round, and a Two makes the next player draw two unless they play a Two.",
                         kPointNothing});
        t.push_back({"The suit to follow and the state of the game are here.", kPointSidebar});
        t.push_back({"Every move is written here, newest at the bottom.", kPointLog});
        t.push_back({"This line always says what to do now. Rules shows the full rules at any time.", kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        if (phase_ == kNominating)
            return "The first card turned up was a" + std::string(derf() ? " Jack" : "n eight") +
                   ". You dealt, so you name the suit the first player must play. Pick the suit you hold most of: "
                   "press its button.";
        if (seat != turn_) return "Waiting for " + seatName(turn_) + ".";
        const Card top = discard_.back();
        const auto can = playable(seat);
        const auto& hand = hands_[static_cast<size_t>(seat)];
        std::string t;
        if (pendingDraw_ > 0 && derf())
            return std::string("A ") + (rankOf(top) == 2 ? "Two" : "Four") + " was played on you: play " +
                   (rankOf(top) == 2 ? "a Two, or a Four of the same suit," : "a Four") +
                   " to pass it on (the cards add up), or press "
                   "Draw " + std::to_string(pendingDraw_) + " to pick them up.";
        if (pendingDraw_ > 0)
            return "A Two was played on you: play a Two of your own to pass the penalty on (it grows by two), or "
                   "press Draw " + std::to_string(pendingDraw_) + " to take the cards. Eights don't help here.";
        if (justDrew_)
            return "You drew the " + cardName(hand.back()) + " and it fits, so you may play it now (click it), or "
                   "press Pass to keep it.";
        const std::string w = derf() ? "Jack" : "eight";
        if (rankOf(top) == wild())
            t = "The top card is a" + std::string(derf() ? " " : "n ") + w + " and its player named " +
                std::string(suitName(suit_)) + ", so you must play a card of that suit - or another " + w + ". ";
        else
            t = "The top card is the " + cardName(top) + ". You may play any " +
                std::string(suitName(suitOf(top) & 3)) + " card or any " + shedding::rankWord(rankOf(top)) +
                ", or a" + (derf() ? " " : "n ") + w + " on anything. ";
        if (can.empty()) {
            t += "You have nothing that fits (the greyed cards don't), so ";
            t += mayDraw(seat) ? "draw a card from the stock." : "you must pass.";
            return t;
        }
        t += "The cards you may play are bright; click one to play it.";
        bool eight = false;
        for (Card c : can) eight = eight || rankOf(c) == wild();
        if (eight)
            t += " After clicking a" + std::string(derf() ? " " : "n ") + w +
                 ", press the button of the suit you want next: the suit you hold most of is usually best. Keep " + w +
                 "s for when nothing else fits - they cost 50 if you are caught with one.";
        if (derf() && hand.size() == 1 && can.empty())
            t += " Your last card does something, and you can't go out on it.";
        if (drawRule() == kDrawAnyTime && mayDraw(seat)) t += " You may also draw instead, but that adds a card.";
        if (hand.size() == 2) t += " Play well: one more card after this and you are out!";
        return t;
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        if (phase_ == kNominating) return {kNominate, seat, {level <= 1 ? rng.below(4) : bestSuit(seat, kNoCard)}};
        if (phase_ != kPlaying) return {};
        const auto legal = legalActions(seat);
        if (legal.size() == 1) return legal[0];
        if (level >= 3) return searchAction(seat, rng);
        return heuristicAction(seat, level, rng);
    }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc;
        const int n = seats();
        const bool seated = viewer >= 0 && viewer < n;
        std::vector<int> counts(static_cast<size_t>(n));
        std::vector<std::string> line2(static_cast<size_t>(n));
        for (int s = 0; s < n; ++s) {
            const size_t k = hands_[static_cast<size_t>(s)].size();
            counts[static_cast<size_t>(s)] = static_cast<int>(k);
            std::string l = std::to_string(k) + (k == 1 ? " card - last card!" : " cards");
            if (!oneHand()) l += "   Penalty " + std::to_string(scores_[static_cast<size_t>(s)]);
            if (s == dealer_) l += "   (dealer)";
            line2[static_cast<size_t>(s)] = l;
        }
        addTable(sc, viewer, n, counts, line2, waitingOn());

        const bool myTurn = seated && phase_ == kPlaying && viewer == turn_;
        Zone stock;
        stock.id = kZoneStock;
        stock.lay = Lay::Pile;
        stock.x = kScreenW / 2 - kCardW - 14;
        stock.y = 270;
        stock.label = "Stock";
        stock.showEmpty = true;
        // Only a stock that can be drawn from is shown as a pile (an empty
        // stock with discards to shuffle counts as one).
        const int left = cardsLeft();
        if (left > 0) stock.cards.push_back(SceneCard{kNoCard, false});
        stock.count = left;
        if (left == 0) stock.label = "Stock: empty";
        stock.target = myTurn && left > 0 && mayDraw(viewer);
        sc.zones.push_back(stock);

        Zone disc;
        disc.id = kZoneDiscard;
        disc.lay = Lay::Pile;
        disc.x = kScreenW / 2 + 14;
        disc.y = 270;
        disc.label = rankOf(discard_.back()) == wild() ? std::string("Suit: ") + suitName(suit_) : "Discards";
        SceneCard top;
        top.card = discard_.back();
        top.glow = true;
        disc.cards.push_back(top);
        disc.count = static_cast<int>(discard_.size());
        sc.zones.push_back(disc);

        std::vector<Card> shown;
        if (seated) {
            shown = sortedHand(hands_[static_cast<size_t>(viewer)]);
            std::function<bool(Card)> ok;
            if (myTurn) {
                const auto p = playable(viewer);
                ok = [p](Card c) { return hasCard(p, c); };
            }
            sc.zones.push_back(handZone(shown, ok, sel));
        }

        const std::string suitWord = suitName(suit_);
        switch (phase_) {
        case kNominating:
            if (seated && viewer == dealer_) {
                sc.prompt = "A" + std::string(derf() ? " Jack" : "n eight") + " was turned up: choose the suit to play.";
                for (int s = 0; s < 4; ++s) sc.buttons.push_back({kBtnSuit + s, suitName(s)});
            } else {
                sc.prompt = seatName(dealer_) + " turned up a" + (derf() ? " Jack" : "n eight") + " and is choosing a suit.";
            }
            break;
        case kPlaying:
            if (myTurn) {
                const auto chosen = selectedCards(sel, kZoneHand, shown);
                const bool eight = chosen.size() == 1 && rankOf(chosen[0]) == wild();
                if (eight) {
                    sc.prompt = "Choose the suit for your " + wildWord() + ".";
                    for (int s = 0; s < 4; ++s) sc.buttons.push_back({kBtnSuit + s, suitName(s)});
                } else if (pendingDraw_ > 0) {
                    sc.prompt = derf() ? std::string("Play ") + (rankOf(discard_.back()) == 2 ? "a Two, or a Four of its suit" : "a Four") +
                                             ", or pick up " + std::to_string(pendingDraw_) + " cards."
                                       : "Play a Two, or draw " + std::to_string(pendingDraw_) + " cards.";
                } else if (justDrew_ && drawRule() == kDrawThenPlay) {
                    sc.prompt = "You may play the card you drew, or pass.";
                } else {
                    sc.prompt = "Match the " + suitWord + " or the " + shedding::rankWord(rankOf(discard_.back())) +
                                ", or play a" + (derf() ? " Jack." : "n eight.");
                    if (rankOf(discard_.back()) == wild())
                        sc.prompt = "Play a " + suitWord.substr(0, suitWord.size() - 1) + " or a" + (derf() ? " Jack" : "n eight") + ", or draw.";
                }
                if (!eight) {
                    std::string label = "Draw";
                    if (pendingDraw_ > 0) {
                        const int n = std::min(pendingDraw_, cardsLeft());
                        label = n == 0 ? "No cards to pick up: go on" : (derf() ? "Pick up " : "Draw ") + std::to_string(n);
                    }
                    sc.buttons.push_back({kBtnDraw, label, mayDraw(viewer)});
                    if (mayPass(viewer)) sc.buttons.push_back({kBtnPass, "Pass"});
                    // Nothing in the hand can be played: point at the one way on.
                    if (playable(viewer).empty()) {
                        if (mayDraw(viewer) && label.rfind("No cards", 0) != 0) sc.prompt = "Nothing fits: click " + label + ".";
                        else if (!mayDraw(viewer) && mayPass(viewer)) sc.prompt = "Nothing fits: click Pass.";
                    }
                }
            } else {
                sc.prompt = "Waiting for " + seatName(turn_) + ".";
            }
            break;
        case kOver: sc.prompt = resultText(); break;
        }

        if (oneHand()) sc.sidebar.push_back("One hand: first out wins");
        else sc.sidebar.push_back("Hand " + std::to_string(handNo_) + "   (game to " + std::to_string(limit()) + ")");
        sc.sidebar.push_back("Suit to follow: " + suitWord);
        if (specials()) {
            sc.sidebar.push_back(std::string("Play goes ") + (dir_ > 0 ? "left (clockwise)" : "right (anticlockwise)"));
            if (pendingDraw_ > 0) sc.sidebar.push_back((derf() ? "To pick up: " : "Twos waiting: draw ") + std::to_string(pendingDraw_));
            if (derf()) sc.sidebar.push_back("Derf's Choice: Jacks are wild");
        }
        if (!oneHand()) {
            sc.sidebar.push_back("");
            sc.sidebar.push_back("Penalty points:");
            for (int s : standings()) sc.sidebar.push_back(seatName(s) + ": " + std::to_string(scores_[static_cast<size_t>(s)]));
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
        if (p.kind == Pick::ButtonPick) {
            if (p.button >= kBtnSuit && p.button < kBtnSuit + 4) {
                const int s = p.button - kBtnSuit;
                if (phase_ == kNominating) {
                    act({kNominate, viewer, {s}});
                } else {
                    const auto chosen = selectedCards(sel, kZoneHand, shown);
                    if (chosen.size() == 1) act({kPlay, viewer, {chosen[0], s}});
                }
            } else if (p.button == kBtnDraw) {
                act({kDraw, viewer, {}});
            } else if (p.button == kBtnPass) {
                act({kPass, viewer, {}});
            }
            return r;
        }
        if (p.zone == kZoneStock) {
            act({kDraw, viewer, {}});
            return r;
        }
        if (p.kind == Pick::CardPick && p.zone == kZoneHand && p.index >= 0 && p.index < static_cast<int>(shown.size())) {
            const Card c = shown[static_cast<size_t>(p.index)];
            if (phase_ != kPlaying || viewer != turn_ || !hasCard(playable(viewer), c)) return r;
            if (rankOf(c) == wild()) {
                const bool was = isSelected(sel, kZoneHand, p.index);
                sel.clear();
                if (!was) sel.push_back(p); // then a suit button
            } else {
                act({kPlay, viewer, {c}});
            }
        }
        return r;
    }

protected:
    void doApply(const Action& a) override {
        const int n = seats();
        auto& hand = hands_[static_cast<size_t>(a.seat)];
        switch (a.type) {
        case kNominate:
            suit_ = a.args[0];
            note(seatName(a.seat) + " names " + suitName(suit_) + ".");
            phase_ = kPlaying;
            return;
        case kPlay: {
            const Card c = a.args[0];
            removeCards(hand, {c});
            discard_.push_back(c);
            justDrew_ = false;
            if (suitOf(c) >= 0) voids_[static_cast<size_t>(a.seat)] &= ~(1 << (suitOf(c) & 3));
            passesInRow_ = 0;
            if (rankOf(c) == wild()) {
                suit_ = a.args[1];
                note(seatName(a.seat) + " plays the " + cardName(c) + " and names " + suitName(suit_) + ".");
            } else {
                suit_ = suitOf(c) & 3;
                note(seatName(a.seat) + " plays the " + cardName(c) + ".");
            }
            if (hand.empty()) {
                note(seatName(a.seat) + " is out!");
                outSeat_ = a.seat;
                endHand();
                return;
            }
            if (hand.size() == 1) note(seatName(a.seat) + " has one card left!");
            int step = 1;
            const int r = rankOf(c);
            if (derf()) {
                if (r == kAce) {
                    if (n > 2) {
                        dir_ = -dir_;
                        note(std::string("Play changes direction: it now goes ") + (dir_ > 0 ? "left" : "right") + ".");
                    } else {
                        step = 0; // two players: another go
                    }
                }
                if (r == 2) pendingDraw_ += 2;
                if (r == 4) pendingDraw_ += 4;
                if (r == 7) step = 2;
                if (r == kEight) step = 0;
                if (step == 0) note(seatName(a.seat) + " has another go.");
                if (r == 7) note(seatName(seatAfter(turn_, 1)) + " misses a turn.");
                if (pendingDraw_ > 0) note(seatName(seatAfter(turn_, 1)) + " must play a " +
                                           (r == 2 ? "Two or a Four of " + std::string(suitName(suitOf(c) & 3)) : "Four") + ", or pick up " +
                                           std::to_string(pendingDraw_) + ".");
            } else if (specials()) {
                if (r == kQueen) step = 2;
                if (r == kAce && n > 2) {
                    dir_ = -dir_;
                    note(std::string("Play changes direction: it now goes ") + (dir_ > 0 ? "left" : "right") + ".");
                }
                if (r == 2) pendingDraw_ += 2;
            }
            turn_ = seatAfter(turn_, step);
            return;
        }
        case kDraw: {
            passesInRow_ = 0;
            if (pendingDraw_ > 0) {
                int got = 0;
                for (; got < pendingDraw_ && refill(); ++got) take(a.seat);
                if (got < pendingDraw_)
                    note(seatName(a.seat) + " should pick up " + std::to_string(pendingDraw_) + " but there " +
                         (got == 0 ? std::string("are no cards") : got == 1 ? std::string("is only 1 card") : "are only " + std::to_string(got) + " cards") +
                         " left to take: the rest are in players' hands.");
                else
                    note(seatName(a.seat) + " draws " + std::to_string(got) + (got == 1 ? " card." : " cards."));
                pendingDraw_ = 0;
                turn_ = seatAfter(turn_, 1);
                return;
            }
            refill();
            // Public inference: someone who draws most likely had nothing of this suit.
            voids_[static_cast<size_t>(a.seat)] |= 1 << (suit_ & 3);
            const Card c = take(a.seat);
            note(seatName(a.seat) + " draws a card.");
            note("You drew the " + cardName(c) + ".", a.seat);
            refill();
            if (drawRule() == kDrawAnyTime) {
                turn_ = seatAfter(turn_, 1);
            } else if (drawRule() == kDrawThenPlay) {
                justDrew_ = true;
                if (!fits(c)) {
                    justDrew_ = false;
                    turn_ = seatAfter(turn_, 1);
                }
            } // kDrawUntil: the same player goes on (draw again or play)
            return;
        }
        case kPass:
            justDrew_ = false;
            note(seatName(a.seat) + " passes.");
            if (++passesInRow_ >= n) {
                note("Nobody can play: the hand is blocked.");
                outSeat_ = -1;
                endHand();
                return;
            }
            turn_ = seatAfter(turn_, 1);
            return;
        }
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // The other hands and the stock are unknown; the discard pile is public.
        std::vector<Card*> slots;
        for (int s = 0; s < seats(); ++s)
            if (s != seat)
                for (Card& c : hands_[static_cast<size_t>(s)]) slots.push_back(&c);
        for (Card& c : stock_) slots.push_back(&c);
        shuffleSlots(slots, rng);
        rng_.reseed(rng.next()); // future reshuffles can't be foreseen either
    }

private:
    std::vector<std::vector<Card>> hands_;
    std::vector<Card> stock_, discard_; // top is last
    std::vector<int> scores_, lastPenalty_;
    // The last hand's penalties, kept when the next hand is dealt (the
    // Expert's play-outs read them after the deal has cleared lastPenalty_).
    std::vector<int> endedPenalty_;
    std::vector<int> voids_; // per seat: suits it drew on (bit per suit), public
    Phase phase_ = kPlaying;
    int handNo_ = 0, dealer_ = 0, turn_ = 0, suit_ = 0, dir_ = 1, pendingDraw_ = 0, passesInRow_ = 0, outSeat_ = -1;
    bool justDrew_ = false; // kDrawThenPlay: the last card in the hand was just drawn and may be played
    bool quiet_ = false;    // computer players' trial games: no log

    // Derf's Choice always draws until you can play.
    int drawRule() const { return derf() ? kDrawUntil : setup_.opt(kOptDrawing); }
    bool specials() const { return setup_.opt(kOptSpecial) != kEightsOnly; }
    bool derf() const { return setup_.opt(kOptSpecial) == kDerf; }
    int wild() const { return derf() ? kJack : kEight; }
    // Penalty points for a card left in hand. Derf's Choice: Jacks 50, Fours
    // 40, Twos 20, the other special cards (Ace, Seven, Eight) 10.
    int points(Card c) const {
        if (derf()) {
            const int r = rankOf(c);
            if (r == kJack) return 50;
            if (r == 4) return 40;
            if (r == 2) return 20;
            if (r == kAce || r == 7 || r == kEight) return 10;
        }
        return penalty(c, wild());
    }
    std::string wildWord() const { return derf() ? "Jack" : "eight"; }
    // Derf's Choice: cards that do something, which nobody may go out on.
    bool power(Card c) const {
        const int r = rankOf(c);
        return derf() && (r == kAce || r == 2 || r == 4 || r == 7 || r == kEight || r == kJack);
    }
    bool reshuffle() const { return setup_.opt(kOptEmpty) == 0; }
    bool oneHand() const { return setup_.opt(kOptLength) == 0; }
    int limit() const { return setup_.opt(kOptLength) == 2 ? 200 : 100; }

    void note(const std::string& t, int seat = -1) {
        if (!quiet_) say(t, seat);
    }

    int seatAfter(int s, int step) const {
        const int n = seats();
        return ((s + dir_ * step) % n + n) % n;
    }

    // May this card go on the discard pile now (ignoring a drawn-card limit)?
    bool fits(Card c) const {
        if (pendingDraw_ > 0) {
            // Derf's Choice: a Two goes on a Two; a Four on a Four, or on a Two
            // of its own suit.
            if (derf()) {
                const Card top = discard_.back();
                if (rankOf(top) == 2) return rankOf(c) == 2 || (rankOf(c) == 4 && suitOf(c) == suitOf(top));
                return rankOf(c) == 4;
            }
            return rankOf(c) == 2;
        }
        if (rankOf(c) == wild()) return true;
        const Card top = discard_.back();
        if (suitOf(c) == suit_) return true;
        return rankOf(top) != wild() && rankOf(c) == rankOf(top);
    }

    std::vector<Card> playable(int seat) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        std::vector<Card> v;
        if (justDrew_ && seat == turn_) {
            if (!hand.empty() && fits(hand.back())) v.push_back(hand.back());
            return v;
        }
        const bool last = hand.size() == 1; // Derf's Choice: not out on a power card
        for (Card c : hand)
            if (fits(c) && !hasCard(v, c) && !(last && power(c))) v.push_back(c);
        return v;
    }

    bool canDrawNow() const { return cardsLeft() > 0; }
    // Cards that can still be drawn: the stock, or the discards under the top
    // card when they may be shuffled into a new one.
    int cardsLeft() const {
        if (!stock_.empty()) return static_cast<int>(stock_.size());
        return reshuffle() ? static_cast<int>(discard_.size()) - 1 : 0;
    }

    bool mayDraw(int seat) const {
        if (pendingDraw_ > 0) return true; // takes what there is
        if (justDrew_ || !canDrawNow()) return false;
        if (drawRule() == kDrawAnyTime) return true;
        return playable(seat).empty();
    }

    bool mayPass(int seat) const {
        if (pendingDraw_ > 0) return false;
        if (justDrew_) return true; // kDrawThenPlay: keep the drawn card
        if (canDrawNow()) return false;
        return drawRule() == kDrawAnyTime || playable(seat).empty();
    }

    // Makes sure the stock has a card if it can; false if there is none.
    bool refill() {
        if (!stock_.empty()) return true;
        if (!reshuffle() || discard_.size() < 2) return false;
        const Card top = discard_.back();
        discard_.pop_back();
        stock_ = discard_;
        discard_ = {top};
        rng_.shuffle(stock_);
        note("The discards are shuffled into a new stock.");
        return true;
    }

    Card take(int seat) {
        const Card c = stock_.back();
        stock_.pop_back();
        hands_[static_cast<size_t>(seat)].push_back(c);
        return c;
    }

    int handPenalty(int s) const {
        if (!lastPenalty_.empty()) return lastPenalty_[static_cast<size_t>(s)];
        int p = 0;
        for (Card c : hands_[static_cast<size_t>(s)]) p += points(c);
        return p;
    }

    void startHand() {
        const int n = seats();
        ++handNo_;
        dealer_ = (n - 1 + handNo_ - 1) % n; // seat 0 starts the first hand
        std::vector<Card> deck = makeDeck(derf() ? 2 : 1); // Derf's Choice: two packs
        rng_.shuffle(deck);
        const size_t each = n == 2 || derf() ? 7 : 5; // Derf's Choice: always seven
        hands_.assign(static_cast<size_t>(n), {});
        for (size_t i = 0; i < each; ++i)
            for (int k = 1; k <= n; ++k) {
                hands_[static_cast<size_t>((dealer_ + k) % n)].push_back(deck.back());
                deck.pop_back();
            }
        discard_ = {deck.back()};
        deck.pop_back();
        stock_ = deck;
        lastPenalty_.clear();
        voids_.assign(static_cast<size_t>(n), 0);
        outSeat_ = -1;
        dir_ = 1;
        pendingDraw_ = 0;
        passesInRow_ = 0;
        justDrew_ = false;
        const Card up = discard_.back();
        suit_ = suitOf(up) & 3;
        turn_ = (dealer_ + 1) % n;
        note("Hand " + std::to_string(handNo_) + ": " + seatName(dealer_) + " deals and turns up the " + cardName(up) + ".");
        phase_ = kPlaying;
        if (rankOf(up) == wild()) {
            phase_ = kNominating;
            return;
        }
        if (derf()) {
            const int r = rankOf(up);
            if (r == kAce && n > 2) {
                dir_ = -1;
                turn_ = (dealer_ + n - 1) % n;
                note("An Ace: play goes right.");
            } else if (r == 2 || r == 4) {
                pendingDraw_ = r;
            } else if (r == 7) {
                turn_ = (dealer_ + 2) % n;
            }
        } else if (specials()) {
            if (rankOf(up) == kAce && n > 2) {
                dir_ = -1;
                turn_ = (dealer_ + n - 1) % n;
                note("An Ace: play goes right.");
            } else if (rankOf(up) == 2) {
                pendingDraw_ = 2;
            } else if (rankOf(up) == kQueen) {
                turn_ = (dealer_ + 2) % n;
            }
        }
    }

    void endHand() {
        const int n = seats();
        std::vector<int> pen(static_cast<size_t>(n));
        for (int s = 0; s < n; ++s) {
            int p = 0;
            for (Card c : hands_[static_cast<size_t>(s)]) p += points(c);
            pen[static_cast<size_t>(s)] = p;
        }
        lastPenalty_ = pen;
        endedPenalty_ = pen;
        std::ostringstream sum;
        sum << "End of hand " << handNo_ << ": "
            << (outSeat_ >= 0 ? seatName(outSeat_) + " went out." : std::string("play was blocked.")) << "\n\n";
        for (int s = 0; s < n; ++s) {
            const auto& h = hands_[static_cast<size_t>(s)];
            sum << seatName(s) << ":  " << pen[static_cast<size_t>(s)] << " penalty";
            if (!h.empty()) sum << " (" << h.size() << (h.size() == 1 ? " card)" : " cards)");
            if (!oneHand()) sum << "   total " << scores_[static_cast<size_t>(s)] + pen[static_cast<size_t>(s)];
            sum << "\n";
        }
        if (oneHand()) {
            phase_ = kOver;
            sum << "\n" << resultText();
            note(resultText());
            pauseQuiet(sum.str());
            return;
        }
        for (int s = 0; s < n; ++s) scores_[static_cast<size_t>(s)] += pen[static_cast<size_t>(s)];
        const int top = *std::max_element(scores_.begin(), scores_.end());
        const int low = *std::min_element(scores_.begin(), scores_.end());
        const int lows = static_cast<int>(std::count(scores_.begin(), scores_.end(), low));
        if (top >= limit() && lows == 1) {
            phase_ = kOver;
            sum << "\n" << resultText();
            note(resultText());
            pauseQuiet(sum.str());
            return;
        }
        if (top >= limit()) sum << "\nThe lowest total is tied: one more hand.";
        pauseQuiet(sum.str());
        startHand();
    }

    void pauseQuiet(const std::string& t) {
        if (!quiet_) pause(t);
    }

    // ---- Computer players -----------------------------------------------------

    // The suit to name: the one held most (not counting eights or `without`).
    int bestSuit(int seat, Card without) const {
        int count[4] = {};
        for (Card c : hands_[static_cast<size_t>(seat)])
            if (c != without && rankOf(c) != wild()) count[suitOf(c) & 3] += 10 + points(c);
        int best = 0;
        for (int s = 1; s < 4; ++s)
            if (count[s] > count[best]) best = s;
        return best;
    }

    Action heuristicAction(int seat, int level, tabletop::Rng& rng) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        const auto can = playable(seat);
        if (can.empty()) {
            if (mayDraw(seat)) return {kDraw, seat, {}};
            return {kPass, seat, {}};
        }
        if (level <= 1) {
            const Card c = can[static_cast<size_t>(rng.below(static_cast<int>(can.size())))];
            if (rankOf(c) == wild()) return {kPlay, seat, {c, rng.below(4)}};
            return {kPlay, seat, {c}};
        }
        int count[4] = {};
        for (Card c : hand)
            if (rankOf(c) != wild()) ++count[suitOf(c) & 3];
        const int next = seatAfter(seat, 1);
        const size_t nextCards = hands_[static_cast<size_t>(next)].size();
        Card best = can[0];
        int bestScore = -1000000;
        for (Card c : can) {
            int sc;
            if (rankOf(c) == wild()) {
                // Keep eights for when nothing else will do, or to go out.
                sc = hand.size() <= 2 ? 500 : -400;
            } else {
                sc = count[suitOf(c) & 3] * 20 + points(c);
                // Changing to a suit we hold more of is good.
                if (suitOf(c) != suit_) sc += (count[suitOf(c) & 3] - count[suit_ & 3]) * 10;
                const int r = rankOf(c);
                if (derf()) {
                    if ((r == 2 || r == 4 || r == 7) && nextCards <= 2) sc += 300; // hit a player about to go out
                    if (r == 4 && pendingDraw_ > 0) sc += 50;                       // pass on the most
                    if (r == kEight) {
                        // Another go: good when something else will follow it.
                        int follow = 0;
                        for (Card f : hand)
                            if (f != c && (suitOf(f) == suitOf(c) || rankOf(f) == kEight || rankOf(f) == wild())) ++follow;
                        sc += follow > 0 ? 120 : -200;
                    }
                } else if (specials()) {
                    if ((r == 2 || r == kQueen) && nextCards <= 2) sc += 300; // hit a player about to go out
                }
            }
            if (sc > bestScore) best = c, bestScore = sc;
        }
        // Normal players without a non-eight play may still draw first.
        if (rankOf(best) == wild() && hand.size() > 2 && drawRule() == kDrawAnyTime && canDrawNow() && level == 2 &&
            nextCards > 2)
            return {kDraw, seat, {}};
        if (rankOf(best) == wild()) return {kPlay, seat, {best, bestSuit(seat, best)}};
        return {kPlay, seat, {best}};
    }

    // After hideFrom: move cards of the suits a player drew on out of their
    // hand, swapping with the stock or with players not known to lack them.
    void fitVoids(int seat, tabletop::Rng& rng) {
        const int n = seats();
        for (int o = 0; o < n; ++o) {
            const int mask = voids_[static_cast<size_t>(o)];
            if (o == seat || mask == 0) continue;
            for (Card& c : hands_[static_cast<size_t>(o)]) {
                if (rankOf(c) == wild() || !(mask >> (suitOf(c) & 3) & 1)) continue;
                std::vector<Card*> swaps;
                for (Card& x : stock_)
                    if (rankOf(x) == wild() || !(mask >> (suitOf(x) & 3) & 1)) swaps.push_back(&x);
                for (int u = 0; u < n; ++u) {
                    if (u == seat || u == o) continue;
                    for (Card& x : hands_[static_cast<size_t>(u)])
                        if (!(mask >> (suitOf(x) & 3) & 1) && !(voids_[static_cast<size_t>(u)] >> (suitOf(c) & 3) & 1))
                            swaps.push_back(&x);
                }
                if (swaps.empty()) continue;
                std::swap(c, *swaps[static_cast<size_t>(rng.below(static_cast<int>(swaps.size())))]);
            }
        }
    }

    void step(const Action& a) {
        if (isLegal(a)) doApply(a);
    }

    // Plays the hand out with Normal players; returns how good it was for `seat`.
    int playout(CrazyEights& sim, int seat, tabletop::Rng& rng) const {
        const int hand = sim.handNo_;
        int guard = 0;
        while (sim.phase_ != kOver && sim.handNo_ == hand && ++guard < 300) {
            const int who = sim.waitingOn()[0];
            Action a = sim.phase_ == kNominating ? Action{kNominate, who, {sim.bestSuit(who, kNoCard)}}
                                                  : sim.heuristicAction(who, 2, rng);
            const bool before = sim.isLegal(a);
            if (!before) a = sim.legalActions(who)[0];
            sim.step(a);
        }
        if (sim.handNo_ != hand || sim.phase_ == kOver) {
            const int mine = sim.endedPenalty_[static_cast<size_t>(seat)];
            int others = 0;
            for (int s = 0; s < seats(); ++s)
                if (s != seat) others += sim.endedPenalty_[static_cast<size_t>(s)];
            if (oneHand()) return (sim.outSeat_ == seat ? 1000 : 0) - mine;
            return (sim.outSeat_ == seat ? 100 : 0) - mine * 4 + others / (seats() - 1);
        }
        int mine = 0;
        for (Card c : sim.hands_[static_cast<size_t>(seat)]) mine += points(c);
        return oneHand() ? -mine : -mine * 4;
    }

    // The Expert: tries each choice against many guesses of the hidden cards.
    Action searchAction(int seat, tabletop::Rng& rng) const {
        std::vector<Action> cands;
        for (const Action& a : legalActions(seat)) {
            // Of an eight's four suits, try the held-most and the suit of the
            // next card we'd want; all four is slower with little gain.
            if (a.type == kPlay && a.args.size() == 2 && a.args[1] != bestSuit(seat, a.args[0])) continue;
            cands.push_back(a);
        }
        if (cands.size() == 1) return cands[0];
        CrazyEights base(*this);
        base.log_.clear();
        base.history_.clear();
        base.quiet_ = true;
        const int sims = std::max(12, 120 / static_cast<int>(cands.size()));
        Action best = cands[0];
        long long bestValue = -(1LL << 60);
        for (const Action& a : cands) {
            long long total = 0;
            for (int k = 0; k < sims; ++k) {
                CrazyEights sim(base);
                sim.hideFrom(seat, rng);
                sim.fitVoids(seat, rng);
                sim.step(a);
                total += playout(sim, seat, rng);
            }
            if (total > bestValue) best = a, bestValue = total;
        }
        return best;
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<CrazyEights>(s); }

} // namespace

namespace shedding {
std::unique_ptr<Match> crazyEightsAt(const Setup& s, const Position& p) { return std::make_unique<CrazyEights>(s, p); }
} // namespace shedding

const GameInfo& crazyEightsInfo() {
    static const GameInfo info{
        "crazyeights",
        "Crazy Eights",
        "Shedding",
        "Match the suit or rank; eights are wild.",
        2,
        6,
        4,
        false,
        {
            {"drawing", "Drawing", "When you may draw from the stock, and what happens next (Derf's Choice: always until you can play).",
             {"Draw one card, any time", "Only when unable; may play the card drawn", "Only when unable; draw until you can play"}, 0,
             kOptSpecial, kDerf, kDrawUntil},
            {"special", "Special cards", "Other cards with powers besides the eights. Derf's Choice: Jacks wild, Aces "
             "reverse, Twos and Fours pick up (adding up), Sevens skip, Eights another go; no going out on those.",
             {"Eights only", "Queens skip, Aces reverse, Twos draw two", "Derf's Choice"}, 0},
            {"emptystock", "When the stock runs out", "What happens when there is nothing left to draw.",
             {"Shuffle the discards into a new stock", "No new stock: pass if you can't play"}, 0},
            {"length", "Game length", "One hand, or penalty points added up to a target (lowest total wins).",
             {"One hand", "To 100 penalty points", "To 200 penalty points"}, 0},
        },
        &create,
        12, // you hold a suit match, a rank match and an eight
    };
    return info;
}

} // namespace ct
