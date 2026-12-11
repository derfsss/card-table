// Go Fish (docs/rules/gofish.md): 2-6 players ask each other for ranks and
// collect books of four.
#include <algorithm>
#include <cstdint>
#include <sstream>

#include "cards/table.hpp"
#include "families/shedding/shedding.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using shedding::listCards;
using shedding::rankPlural;

enum Opt { kOptEnding, kOptAfterFail, kOptAsking };
enum ActType { kAsk = 0 };
enum Phase { kPlaying, kOver };
enum ZoneId { kZoneStock = 1, kZoneBooks = 100 }; // kZoneBooks + seat
enum ButtonId { kBtnAsk = 1, kBtnCard = 20 };      // kBtnAsk + seat; kBtnCard + suit

constexpr int kRanks = 15;   // indexed by rank 2..14
constexpr int kUnknown = -1; // knownAt_: nobody knows where it is
constexpr int kBooked = -2;  // knownAt_: in a book

int bit(int rank) { return 1 << rank; }

class GoFish : public Match {
public:
    explicit GoFish(const Setup& s) : Match(s) {
        const int n = seats();
        std::vector<Card> deck = makeDeck();
        rng_.shuffle(deck);
        reset();
        const size_t each = n == 2 ? 7 : 5;
        for (size_t i = 0; i < each; ++i)
            for (int k = 0; k < n; ++k) {
                hands_[static_cast<size_t>(k)].push_back(deck.back());
                deck.pop_back();
            }
        stock_ = deck;
        say("The cards are dealt.");
        for (int k = 0; k < n; ++k) checkBooks(k);
        checkEnd();
    }
    GoFish(const Setup& s, const shedding::Position& p) : Match(s) {
        reset();
        hands_ = p.hands;
        hands_.resize(static_cast<size_t>(seats()));
        stock_ = p.stock;
        turn_ = p.turn;
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<GoFish>(*this); }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        if (phase_ == kOver) return {};
        return {turn_};
    }

    bool isLegal(const Action& a) const override {
        if (phase_ != kPlaying || a.type != kAsk || a.seat != turn_ || a.args.size() != 2) return false;
        const int o = a.args[0];
        if (o < 0 || o >= seats() || o == a.seat || hands_[static_cast<size_t>(o)].empty()) return false;
        const auto& hand = hands_[static_cast<size_t>(a.seat)];
        if (exactCard()) {
            const Card c = a.args[1];
            if (c < 0 || c >= 52 || hasCard(hand, c)) return false;
            return holdsRank(a.seat, rankOf(c));
        }
        const int r = a.args[1];
        return r >= 2 && r <= kAce && holdsRank(a.seat, r);
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (phase_ != kPlaying || seat != turn_) return v;
        for (int o = 0; o < seats(); ++o) {
            if (o == seat || hands_[static_cast<size_t>(o)].empty()) continue;
            for (int r = 2; r <= kAce; ++r) {
                if (!holdsRank(seat, r)) continue;
                if (!exactCard()) {
                    v.push_back({kAsk, seat, {o, r}});
                    continue;
                }
                for (int s = 0; s < 4; ++s)
                    if (!hasCard(hands_[static_cast<size_t>(seat)], makeCard(s, r))) v.push_back({kAsk, seat, {o, makeCard(s, r)}});
            }
        }
        return v;
    }

    std::vector<int> standings() const override {
        std::vector<int> order(static_cast<size_t>(seats()));
        for (int s = 0; s < seats(); ++s) order[static_cast<size_t>(s)] = s;
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return books(a) > books(b); });
        return order;
    }

    // Everyone with the most books (a tie is a shared win).
    std::vector<int> winners() const override {
        const auto st = standings();
        std::vector<int> w;
        for (int s : st)
            if (books(s) == books(st[0])) w.push_back(s);
        return w;
    }

    std::string resultText() const override {
        const auto st = standings();
        const int top = books(st[0]);
        std::vector<std::string> names;
        for (int s : st)
            if (books(s) == top) names.push_back(seatName(s));
        const std::string b = std::to_string(top) + (top == 1 ? " book" : " books");
        if (names.size() == 1) return names[0] + " wins with " + b + "!";
        std::string t;
        for (size_t i = 0; i < names.size(); ++i) t += (i ? (i + 1 == names.size() ? " and " : ", ") : "") + names[i];
        return t + " tie with " + b + "!";
    }

    std::string resultScore(int s) const override { return countOf(books(s), "book"); }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int n = seats();
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Go Fish. The aim is to collect BOOKS: all four cards of one rank, such as four "
                     "Sevens. Whoever has the most books at the end wins.",
                     kPointNothing});
        t.push_back({"These are your cards. Only you can see them.", kZoneHand});
        t.push_back({"The other players. On your turn you ask one of them for a rank you already hold - say, "
                     "Sevens. If they have any, they must give you all of them, and you ask again.",
                     kZoneOpponent + (viewer + 1) % n});
        t.push_back({"If they have none, they say \"Go fish!\" and you draw a card from here. If it is the rank you "
                     "asked for, you go again; if not, the turn passes on.",
                     kZoneStock});
        t.push_back({"When you hold all four of a rank, the book is put down here automatically. The others' books "
                     "are listed on their name plates.",
                     kZoneBooks + viewer});
        t.push_back({std::string("The game ends ") +
                         (allBooks() ? "when all 13 books are made." : "as soon as someone runs out of cards or the stock is empty."),
                     kPointNothing});
        t.push_back({"Listen to the others: whoever asks for a rank must hold one. What everyone is known to hold is "
                     "listed here.",
                     kPointSidebar});
        t.push_back({"Every ask and answer is written here, newest at the bottom.", kPointLog});
        t.push_back({"To ask: click one of your cards, then click the player's cards (or press their Ask button).",
                     kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        if (seat != turn_) return "Waiting for " + seatName(turn_) + ".";
        std::string t = "Your turn: ask a player for a rank you hold. ";
        // What the table knows that helps.
        for (int o = 0; o < seats(); ++o) {
            if (o == seat || hands_[static_cast<size_t>(o)].empty()) continue;
            for (int r = 2; r <= kAce; ++r)
                if (holdsRank(seat, r) && knownHolds(o, r))
                    return t + seatName(o) + " is known to hold " + rankPlural(r) +
                           " (they asked for them, or were given them), and so do you: ask " + seatName(o) +
                           " for " + rankPlural(r) + "! Click one of your " + rankPlural(r) + ", then click " +
                           seatName(o) + "'s cards.";
        }
        t += "Nobody is known to hold any of your ranks, so it is a guess: ask for a rank you hold two or three "
             "of (you are closer to a book), and ask someone with plenty of cards who hasn't said \"Go fish\" to "
             "that rank. Click your card, then click the player's cards.";
        if (exactCard()) t += " Then choose which exact card to ask for with the buttons.";
        return t;
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        const auto legal = legalActions(seat);
        if (legal.empty()) return {};
        if (level <= 1) return legal[static_cast<size_t>(rng.below(static_cast<int>(legal.size())))];
        const auto& hand = hands_[static_cast<size_t>(seat)];
        int count[kRanks] = {};
        for (Card c : hand) ++count[rankOf(c)];
        // Cards whose place is unknown to us (not ours, not known, not booked).
        int unknownTotal = 0, unknownOfRank[kRanks] = {};
        for (Card c = 0; c < 52; ++c) {
            if (hasCard(hand, c) || knownAt_[static_cast<size_t>(c)] != kUnknown) continue;
            ++unknownTotal;
            ++unknownOfRank[rankOf(c)];
        }
        int unknownInHand[kMaxSeats] = {};
        for (int o = 0; o < seats(); ++o)
            for (Card c : hands_[static_cast<size_t>(o)])
                if (o != seat && knownAt_[static_cast<size_t>(c)] == kUnknown) ++unknownInHand[o];
        Action best = legal[0];
        long long bestScore = -(1LL << 60);
        for (const Action& a : legal) {
            const int o = a.args[0];
            const int r = exactCard() ? rankOf(a.args[1]) : a.args[1];
            long long sc;
            int known = 0;
            for (Card c : hands_[static_cast<size_t>(o)])
                if (rankOf(c) == r && knownAt_[static_cast<size_t>(c)] == o) ++known;
            if (exactCard()) {
                const Card want = a.args[1];
                if (knownAt_[static_cast<size_t>(want)] == o) sc = 100000;
                else if (knownAt_[static_cast<size_t>(want)] != kUnknown) sc = -100000; // known elsewhere
                else if (lacks_[static_cast<size_t>(o)] >> want & 1) sc = -50000;    // they said "Go fish" to it
                else sc = unknownTotal ? 10000LL * unknownInHand[o] / unknownTotal : 0;
                if (knownHolds(o, r) && known == 0 && knownAt_[static_cast<size_t>(want)] == kUnknown)
                    sc += 3000; // they hold one of the unknown cards of this rank
            } else if (known > 0 || knownHolds(o, r)) {
                sc = 100000 + known * 1000;
            } else if (denied(o, r)) {
                sc = -50000;
            } else {
                // Chance that o holds at least one of the unknown r cards.
                sc = shedding::chanceAtLeast(unknownTotal, unknownOfRank[r], unknownInHand[o], 1) * 10LL;
            }
            if (level >= 3) {
                // Experts prefer ranks close to a book, and ranks others asked
                // for least (so they don't fish them first).
                sc += count[r] * 400;
                for (int p = 0; p < seats(); ++p)
                    if (p != seat && p != o && knownHolds(p, r)) sc -= 300;
            } else {
                sc += count[r] * 100;
            }
            if (sc > bestScore) best = a, bestScore = sc;
        }
        return best;
    }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc;
        const int n = seats();
        const bool seated = viewer >= 0 && viewer < n;
        std::vector<int> counts(static_cast<size_t>(n));
        std::vector<std::string> line2(static_cast<size_t>(n));
        // The seat whose books are laid out above the hand (the others' books
        // are listed by rank on their plates).
        const int booksShown = seated ? viewer : 0;
        for (int s = 0; s < n; ++s) {
            const size_t k = hands_[static_cast<size_t>(s)].size();
            counts[static_cast<size_t>(s)] = static_cast<int>(k);
            std::string l = countOf(static_cast<long long>(k), "card") + "  ";
            if (s == booksShown) {
                l += countOf(books(s), "book");
            } else if (books(s) == 0) {
                l += "no books";
            } else {
                auto ranks = books_[static_cast<size_t>(s)];
                std::sort(ranks.begin(), ranks.end());
                l += "books:";
                for (int r : ranks) l += " " + shortRank(r);
            }
            line2[static_cast<size_t>(s)] = l;
        }
        addTable(sc, viewer, n, counts, line2, waitingOn());

        Zone stock;
        stock.id = kZoneStock;
        stock.lay = Lay::Pile;
        stock.x = kScreenW / 2 - kCardW / 2;
        stock.y = 230;
        stock.label = "Stock";
        stock.showEmpty = true;
        if (!stock_.empty()) stock.cards.push_back(SceneCard{kNoCard, false});
        stock.count = static_cast<int>(stock_.size());
        sc.zones.push_back(stock);

        // The viewer's books: one card of each, above the hand, centred
        // under the label (an empty place too).
        {
            Zone z;
            z.id = kZoneBooks + booksShown;
            z.lay = Lay::Fan;
            z.scale = 0.5f;
            for (int r : books_[static_cast<size_t>(booksShown)]) z.cards.push_back(SceneCard{makeCard(kSpades, r), true});
            z.w = z.cards.empty() ? 0 : 300;
            z.y = 425;
            z.x = kScreenW / 2 - zoneRect(z).w / 2;
            z.label = seated ? "Your books" : "Books";
            z.showEmpty = seated;
            sc.zones.push_back(z);
        }

        std::vector<Card> shown;
        const bool myTurn = seated && phase_ == kPlaying && viewer == turn_;
        if (seated) {
            shown = sortedHand(hands_[static_cast<size_t>(viewer)]);
            sc.zones.push_back(handZone(shown, nullptr, sel));
        }

        if (phase_ == kOver) {
            sc.prompt = resultText();
        } else if (myTurn) {
            const auto chosen = selectedCards(sel, kZoneHand, shown);
            const int target = selectedTarget(sel);
            int askable = 0;
            for (int o = 0; o < n; ++o) askable += o != viewer && !hands_[static_cast<size_t>(o)].empty();
            if (chosen.empty()) {
                // With several to ask, both steps: the rank, then who.
                sc.prompt = askable > 1 ? "Your turn: click a card, then choose who to ask."
                                        : "Your turn: click a card to ask for its rank.";
            } else if (!exactCard() || target < 0) {
                sc.prompt = "Ask for " + rankPlural(rankOf(chosen[0])) + ": click a player's cards, or press Ask.";
            } else {
                sc.prompt = "Ask " + seatName(target) + " for which " + shedding::rankWord(rankOf(chosen[0])) + "?";
                for (int s = 0; s < 4; ++s) {
                    const Card c = makeCard(s, rankOf(chosen[0]));
                    if (!hasCard(hands_[static_cast<size_t>(viewer)], c))
                        sc.buttons.push_back({kBtnCard + s, shortName(c)});
                }
            }
            if (!exactCard() || target < 0)
                for (int o = 0; o < n; ++o)
                    if (o != viewer && !hands_[static_cast<size_t>(o)].empty())
                        sc.buttons.push_back({kBtnAsk + o, "Ask " + seatName(o), !chosen.empty()});
        } else {
            sc.prompt = "Waiting for " + seatName(turn_) + ".";
        }

        // Kept short: the sidebar must stay clear of the seats.
        sc.sidebar.push_back("Stock: " + std::to_string(stock_.size()) + (stock_.size() == 1 ? " card" : " cards"));
        sc.sidebar.push_back(allBooks() ? "Ends when all books are made" : "Ends: empty hand or stock");
        sc.sidebar.push_back("Known to hold:");
        bool any = false;
        for (int s = 0; s < n; ++s) {
            if (s == viewer) continue;
            std::string l;
            for (int r = 2; r <= kAce; ++r)
                if (knownHolds(s, r)) l += (l.empty() ? "" : ", ") + shortRank(r);
            if (l.empty()) continue;
            sc.sidebar.push_back("  " + seatName(s) + ": " + l);
            any = true;
        }
        if (!any) sc.sidebar.push_back("  nothing yet");
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer < 0 || viewer >= seats() || phase_ != kPlaying || viewer != turn_) return r;
        const auto shown = sortedHand(hands_[static_cast<size_t>(viewer)]);
        const auto chosen = selectedCards(sel, kZoneHand, shown);
        auto act = [&](const Action& a) {
            if (isLegal(a)) {
                r.act = true;
                r.action = a;
                sel.clear();
            }
        };
        auto chooseTarget = [&](int o) {
            if (chosen.empty() || o < 0 || o >= seats() || o == viewer || hands_[static_cast<size_t>(o)].empty()) return;
            if (!exactCard()) {
                act({kAsk, viewer, {o, rankOf(chosen[0])}});
                return;
            }
            std::vector<Pick> keep;
            for (const Pick& q : sel)
                if (q.kind == Pick::CardPick && q.zone == kZoneHand) keep.push_back(q);
            keep.push_back({Pick::ZonePick, kZoneOpponent + o, -1, -1});
            sel = keep;
        };
        if (p.kind == Pick::CardPick && p.zone == kZoneHand && p.index >= 0 && p.index < static_cast<int>(shown.size())) {
            const bool was = isSelected(sel, kZoneHand, p.index);
            sel.clear();
            if (!was) sel.push_back(p);
        } else if (p.zone >= kZoneOpponent && p.zone < kZoneOpponent + kMaxSeats &&
                   (p.kind == Pick::CardPick || p.kind == Pick::ZonePick)) {
            chooseTarget(p.zone - kZoneOpponent);
        } else if (p.kind == Pick::ButtonPick && p.button >= kBtnAsk && p.button < kBtnAsk + kMaxSeats) {
            chooseTarget(p.button - kBtnAsk);
        } else if (p.kind == Pick::ButtonPick && p.button >= kBtnCard && p.button < kBtnCard + 4) {
            const int o = selectedTarget(sel);
            if (!chosen.empty() && o >= 0) act({kAsk, viewer, {o, makeCard(p.button - kBtnCard, rankOf(chosen[0]))}});
        }
        return r;
    }

protected:
    void doApply(const Action& a) override {
        const int me = a.seat, o = a.args[0];
        const bool exact = exactCard();
        const Card want = exact ? a.args[1] : kNoCard;
        const int r = exact ? rankOf(want) : a.args[1];
        auto& mine = hands_[static_cast<size_t>(me)];
        auto& theirs = hands_[static_cast<size_t>(o)];
        say(seatName(me) + " asks " + seatName(o) + " for " + (exact ? "the " + cardName(want) : rankPlural(r)) + ".");
        asked_[static_cast<size_t>(me)] |= bit(r); // the asker holds one
        denied_[static_cast<size_t>(me)] &= ~bit(r);
        std::vector<Card> got;
        for (Card c : theirs)
            if (exact ? c == want : rankOf(c) == r) got.push_back(c);
        if (!got.empty()) {
            removeCards(theirs, got);
            for (Card c : got) {
                mine.push_back(c);
                knownAt_[static_cast<size_t>(c)] = me;
            }
            if (!exact) {
                asked_[static_cast<size_t>(o)] &= ~bit(r); // they have none left
                denied_[static_cast<size_t>(o)] |= bit(r);
            }
            say(seatName(o) + " gives " + seatName(me) + " " +
                (exact ? "the " + cardName(want) : listCards(got)) + ".");
            checkBooks(me);
            refillIfEmpty(o);
            refillIfEmpty(me);
            if (checkEnd()) return;
            if (mine.empty()) passTurn(me); // out of cards and nothing to draw
            return;                         // another turn
        }
        if (!exact) denied_[static_cast<size_t>(o)] |= bit(r);
        else lacks_[static_cast<size_t>(o)] |= std::uint64_t{1} << want;
        say(seatName(o) + " says \"Go fish!\"");
        if (stock_.empty()) {
            say("There is no stock to fish from.");
            passTurn(afterFail() ? o : me);
            return;
        }
        const Card c = stock_.back();
        stock_.pop_back();
        mine.push_back(c);
        denied_[static_cast<size_t>(me)] = 0; // the new card could be anything
        lacks_[static_cast<size_t>(me)] = 0;
        const bool lucky = exact ? c == want : rankOf(c) == r;
        if (lucky) {
            knownAt_[static_cast<size_t>(c)] = me;
            say(seatName(me) + " draws the " + cardName(c) + " - the card asked for - and goes again.");
        } else {
            say(seatName(me) + " draws a card.");
            say("You drew the " + cardName(c) + ".", me);
        }
        checkBooks(me);
        refillIfEmpty(me);
        if (checkEnd()) return;
        if (!lucky || mine.empty()) passTurn(afterFail() && !lucky ? o : me);
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // Unknown: the stock and every card in another hand that nobody saw
        // change hands. Cards that were given (or shown when drawn) stay put.
        std::vector<Card*> slots;
        for (int s = 0; s < seats(); ++s) {
            if (s == seat) continue;
            for (Card& c : hands_[static_cast<size_t>(s)])
                if (knownAt_[static_cast<size_t>(c)] != s) slots.push_back(&c);
        }
        for (Card& c : stock_) slots.push_back(&c);
        shuffleSlots(slots, rng);
    }

private:
    std::vector<std::vector<Card>> hands_;
    std::vector<std::vector<int>> books_; // ranks, per seat
    std::vector<Card> stock_;             // top is last
    std::vector<int> knownAt_;            // per card: the seat everyone knows holds it, or kUnknown / kBooked
    std::vector<int> asked_, denied_;     // per seat: ranks it is known to hold / known not to hold (bits)
    std::vector<std::uint64_t> lacks_;    // per seat: exact cards it was asked for and didn't have (bits)
    Phase phase_ = kPlaying;
    int turn_ = 0;

    bool allBooks() const { return setup_.opt(kOptEnding) == 1; }
    bool afterFail() const { return setup_.opt(kOptAfterFail) == 1; }
    bool exactCard() const { return setup_.opt(kOptAsking) == 1; }

    void reset() {
        const int n = seats();
        hands_.assign(static_cast<size_t>(n), {});
        books_.assign(static_cast<size_t>(n), {});
        knownAt_.assign(52, kUnknown);
        asked_.assign(static_cast<size_t>(n), 0);
        denied_.assign(static_cast<size_t>(n), 0);
        lacks_.assign(static_cast<size_t>(n), 0);
        phase_ = kPlaying;
        turn_ = 0;
    }

    int books(int s) const { return static_cast<int>(books_[static_cast<size_t>(s)].size()); }

    bool holdsRank(int s, int r) const {
        for (Card c : hands_[static_cast<size_t>(s)])
            if (rankOf(c) == r) return true;
        return false;
    }
    // Is seat s publicly known to hold a card of rank r?
    bool knownHolds(int s, int r) const {
        if (asked_[static_cast<size_t>(s)] & bit(r)) return true;
        for (Card c = 0; c < 52; ++c)
            if (rankOf(c) == r && knownAt_[static_cast<size_t>(c)] == s) return true;
        return false;
    }
    bool denied(int s, int r) const { return (denied_[static_cast<size_t>(s)] & bit(r)) != 0; }

    static std::string shortRank(int r) {
        static const char* const n[] = {"2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A"};
        return r >= 2 && r <= kAce ? n[r - 2] : "?";
    }

    int selectedTarget(const std::vector<Pick>& sel) const {
        for (const Pick& p : sel)
            if (p.kind == Pick::ZonePick && p.zone >= kZoneOpponent && p.zone < kZoneOpponent + seats()) return p.zone - kZoneOpponent;
        return -1;
    }

    void checkBooks(int s) {
        auto& h = hands_[static_cast<size_t>(s)];
        for (int r = 2; r <= kAce; ++r) {
            std::vector<Card> four;
            for (Card c : h)
                if (rankOf(c) == r) four.push_back(c);
            if (four.size() != 4) continue;
            removeCards(h, four);
            for (Card c : four) knownAt_[static_cast<size_t>(c)] = kBooked;
            books_[static_cast<size_t>(s)].push_back(r);
            for (auto& m : asked_) m &= ~bit(r);
            say(seatName(s) + " makes a book of " + rankPlural(r) + "!");
        }
    }

    // All-books game: an empty hand draws five (or the rest of the stock).
    void refillIfEmpty(int s) {
        if (!allBooks() || !hands_[static_cast<size_t>(s)].empty() || stock_.empty()) return;
        int k = 0;
        std::vector<Card> got;
        while (k < 5 && !stock_.empty()) {
            got.push_back(stock_.back());
            hands_[static_cast<size_t>(s)].push_back(stock_.back());
            stock_.pop_back();
            ++k;
        }
        denied_[static_cast<size_t>(s)] = 0;
        lacks_[static_cast<size_t>(s)] = 0;
        say(seatName(s) + " has no cards and draws " + std::to_string(k) + " from the stock.");
        say("You drew " + listCards(got) + ".", s);
        checkBooks(s);
        refillIfEmpty(s);
    }

    bool checkEnd() {
        bool over = false;
        if (allBooks()) {
            int total = 0;
            for (int s = 0; s < seats(); ++s) total += books(s);
            over = total == 13;
        } else {
            over = stock_.empty();
            for (const auto& h : hands_) over = over || h.empty();
        }
        if (!over) return false;
        phase_ = kOver;
        std::ostringstream sum;
        sum << "Game over";
        if (!allBooks()) {
            std::vector<std::string> out;
            for (int s = 0; s < seats(); ++s)
                if (hands_[static_cast<size_t>(s)].empty()) out.push_back(seatName(s));
            std::string who;
            for (size_t i = 0; i < out.size(); ++i) who += (i ? (i + 1 == out.size() ? " and " : ", ") : "") + out[i];
            if (stock_.empty()) sum << ": the stock has run out.";
            else sum << ": " << who << (out.size() == 1 ? " has" : " have") << " run out of cards.";
        }
        sum << "\n\n";
        for (int s : standings()) sum << seatName(s) << ":  " << countOf(books(s), "book") << "\n";
        sum << "\n" << resultText();
        say(resultText());
        pause(sum.str());
        return true;
    }

    // The turn goes to `to` if it holds cards, else on to the next that does.
    void passTurn(int to) {
        const int n = seats();
        for (int i = 0; i < n; ++i) {
            const int t = (to + i) % n;
            if (to == turn_ && i == 0) continue; // passing on from the current player
            if (!hands_[static_cast<size_t>(t)].empty()) {
                turn_ = t;
                return;
            }
        }
        // Nobody else holds cards: only possible when every book is made.
        checkEnd();
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<GoFish>(s); }

} // namespace

namespace shedding {
std::unique_ptr<Match> goFishAt(const Setup& s, const Position& p) { return std::make_unique<GoFish>(s, p); }
} // namespace shedding

const GameInfo& goFishInfo() {
    static const GameInfo info{
        "gofish",
        "Go Fish",
        "Family games",
        "Ask for cards and collect books of four.",
        2,
        6,
        4,
        false,
        {
            {"ending", "End of the game", "When the game stops; the most books wins.",
             {"When a hand or the stock runs out", "When all 13 books are made"}, 0},
            {"afterfail", "After \"Go fish\"", "Who plays next when an ask fails and the card drawn isn't the one asked for.",
             {"The turn passes left", "The turn passes to the player asked"}, 0},
            {"asking", "Asking", "Ask for a whole rank, or for one exact card of a rank you hold.",
             {"For a rank", "For an exact card"}, 0},
        },
        &create,
        1,
    };
    return info;
}

} // namespace ct
