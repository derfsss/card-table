// Cheat (docs/rules/cheat.md): 3-6 players play cards face down claiming a
// rank; anyone may call "Cheat!" and the loser of the challenge picks up.
#include <algorithm>
#include <sstream>

#include "cards/table.hpp"
#include "families/shedding/shedding.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using shedding::listCards;
using shedding::rankPlural;

enum Opt { kOptOrder, kOptCount };
enum Order { kUp = 0, kDown = 1, kUpOrDown = 2, kSameOrNext = 3 };
enum ActType { kPlay = 0, kRespond = 1 };
enum Phase { kPlaying, kChallenge, kOver };
enum ZoneId { kZonePile = 1, kZoneShown = 2 };
enum ButtonId { kBtnCheat = 1, kBtnLetGo = 2, kBtnClaim = 10 }; // kBtnClaim + rank

constexpr int kUnknown = -1, kInPile = 100; // seen_ values besides a seat
constexpr int kPending = -1, kNotAsked = -2; // responses_ besides 0 (let go) and 1 (cheat)

int rankUp(int r) { return r == kKing ? kAce : r == kAce ? 2 : r + 1; }
int rankDown(int r) { return r == 2 ? kAce : r == kAce ? kKing : r - 1; }

// The viewer's hand as shown: by rank (Cheat is about ranks), Aces first as
// in the calling order, then by suit. The stored hand is never reordered.
std::vector<Card> byRank(std::vector<Card> h) {
    auto key = [](Card c) { return (rankOf(c) == kAce ? 1 : rankOf(c)) * 4 + suitOf(c); };
    std::stable_sort(h.begin(), h.end(), [&](Card a, Card b) { return key(a) < key(b); });
    return h;
}

class Cheat : public Match {
public:
    explicit Cheat(const Setup& s) : Match(s) {
        const int n = seats();
        std::vector<Card> deck = makeDeck();
        rng_.shuffle(deck);
        hands_.assign(static_cast<size_t>(n), {});
        turn_ = rng_.below(n); // pagat: the first player is chosen at random
        for (size_t i = 0; i < deck.size(); ++i) hands_[static_cast<size_t>((turn_ + static_cast<int>(i)) % n)].push_back(deck[i]);
        init();
        say(seatName(turn_) + " is chosen to start.");
    }
    Cheat(const Setup& s, const shedding::Position& p) : Match(s) {
        hands_ = p.hands;
        hands_.resize(static_cast<size_t>(seats()));
        pile_ = p.pile;
        turn_ = p.turn;
        init();
        if (p.rank >= 2) need_ = p.rank;
        for (auto& v : seen_)
            for (Card c : pile_) v[static_cast<size_t>(c)] = kUnknown;
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Cheat>(*this); }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        std::vector<int> w;
        if (phase_ == kPlaying) w.push_back(turn_);
        else if (phase_ == kChallenge)
            for (int s = 0; s < seats(); ++s)
                if (responses_[static_cast<size_t>(s)] == kPending) w.push_back(s);
        return w;
    }

    bool isLegal(const Action& a) const override {
        if (a.seat < 0 || a.seat >= seats()) return false;
        if (a.type == kRespond)
            return phase_ == kChallenge && responses_[static_cast<size_t>(a.seat)] == kPending && a.args.size() == 1 &&
                   (a.args[0] == 0 || a.args[0] == 1);
        if (a.type != kPlay || phase_ != kPlaying || a.seat != turn_ || a.args.size() < 2) return false;
        const auto claims = allowedClaims();
        if (std::find(claims.begin(), claims.end(), a.args[0]) == claims.end()) return false;
        std::vector<Card> cs(a.args.begin() + 1, a.args.end());
        if (static_cast<int>(cs.size()) > maxCards()) return false;
        return hasAll(hands_[static_cast<size_t>(a.seat)], cs);
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (phase_ == kChallenge && responses_[static_cast<size_t>(seat)] == kPending) {
            v.push_back({kRespond, seat, {1}});
            v.push_back({kRespond, seat, {0}});
            return v;
        }
        if (phase_ != kPlaying || seat != turn_) return v;
        // Every set of 1 to 4 cards, with every claim (any number: up to 4 listed).
        const auto& h = hands_[static_cast<size_t>(seat)];
        const int m = static_cast<int>(h.size());
        const int most = std::min(4, std::min(m, maxCards()));
        std::vector<std::vector<int>> sets;
        std::vector<int> idx;
        auto rec = [&](auto&& self, int from) -> void {
            if (!idx.empty()) {
                std::vector<int> cs;
                for (int i : idx) cs.push_back(h[static_cast<size_t>(i)]);
                sets.push_back(cs);
            }
            if (static_cast<int>(idx.size()) == most) return;
            for (int i = from; i < m; ++i) {
                idx.push_back(i);
                self(self, i + 1);
                idx.pop_back();
            }
        };
        rec(rec, 0);
        for (int r : allowedClaims())
            for (const auto& cs : sets) {
                std::vector<int> args{r};
                args.insert(args.end(), cs.begin(), cs.end());
                v.push_back({kPlay, seat, args});
            }
        return v;
    }

    std::vector<int> standings() const override {
        std::vector<int> order(static_cast<size_t>(seats()));
        for (int s = 0; s < seats(); ++s) order[static_cast<size_t>(s)] = s;
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
            return hands_[static_cast<size_t>(a)].size() < hands_[static_cast<size_t>(b)].size();
        });
        return order;
    }

    std::string resultText() const override {
        if (winner_ >= 0) return seatName(winner_) + " is out of cards and wins!";
        return Match::resultText();
    }

    std::string resultScore(int s) const override {
        return countOf(static_cast<long long>(hands_[static_cast<size_t>(s)].size()), "card") + " left";
    }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int n = seats();
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Cheat. The aim is to be the first to get rid of all your cards - by playing them "
                     "face down and, when you have to, lying about what they are.",
                     kPointNothing});
        t.push_back({"These are your cards. Only you can see them.", kZoneHand});
        t.push_back({"The other players. You only see how many cards they hold.", kZoneOpponent + (viewer + 1) % n});
        t.push_back({"This is the pile. Each player in turn puts 1 to 4 cards here face down and says what they "
                     "are. The rank to call goes in order: Aces, Twos, Threes ... Kings, then Aces again.",
                     kZonePile});
        t.push_back({"If you have none of the rank you must call, play other cards and pretend! But after every "
                     "play, anyone may call \"Cheat!\". The cards are turned over: if they were a lie, the player "
                     "who played them picks up the whole pile; if they were true, the challenger does.",
                     kZonePile});
        t.push_back({"The rank to call now and the size of the pile are here.", kPointSidebar});
        t.push_back({"Every play and challenge is written here, newest at the bottom.", kPointLog});
        t.push_back({"This line says what to do now: choose cards and press Play, or decide whether to call "
                     "Cheat! on someone else's play.",
                     kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        const auto& hand = hands_[static_cast<size_t>(seat)];
        if (phase_ == kChallenge) {
            if (responses_[static_cast<size_t>(seat)] != kPending) return "Waiting for the others to decide.";
            int mine = 0;
            for (Card c : hand) mine += rankOf(c) == lastClaim_;
            std::string t = seatName(lastSeat_) + " played " + std::to_string(lastCount_) + " card" +
                            (lastCount_ == 1 ? "" : "s") + " and called them " + rankPlural(lastClaim_) + ". You hold " +
                            std::to_string(mine) + " " + (mine == 1 ? shedding::rankWord(lastClaim_) : rankPlural(lastClaim_)) +
                            " yourself. ";
            if (mine + lastCount_ > 4)
                return t + "There are only four of each rank, so that MUST be a lie: call Cheat!";
            if (hands_[static_cast<size_t>(lastSeat_)].empty())
                return t + "Those were their last cards: if nobody challenges, they win! Calling Cheat! is the only "
                           "way to stop them.";
            return t + "If you call Cheat! and they lied, they pick up the pile (" + std::to_string(pile_.size()) +
                   " cards); if they told the truth, YOU pick it up. The more of that rank you hold, the less likely "
                   "they are to have them.";
        }
        if (seat != turn_) return "Waiting for " + seatName(turn_) + ".";
        const auto claims = allowedClaims();
        std::string t = "Your turn: play 1 to " + std::to_string(std::min(4, maxCards())) + " cards face down and call them ";
        for (size_t i = 0; i < claims.size(); ++i)
            t += (i ? (i + 1 == claims.size() ? " or " : ", ") : "") + rankPlural(claims[i]);
        t += ". ";
        int have = 0;
        for (Card c : hand)
            for (int r : claims) have += rankOf(c) == r;
        if (have > 0)
            t += "You have some, so you can tell the truth: click them all, then press the Play as ... button.";
        else
            t += "You have none, so you must bluff: pick one card you won't need soon (a rank that won't be your "
                 "turn to call for a while) and play it as if it were right. One card is less suspicious than several.";
        if (static_cast<int>(hand.size()) <= std::min(4, maxCards()))
            t += " You could play your last cards now - but expect a challenge, so it had better be the truth!";
        return t;
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        if (phase_ == kChallenge) return {kRespond, seat, {decideChallenge(seat, level, rng) ? 1 : 0}};
        if (phase_ != kPlaying) return {};
        return choosePlay(seat, level, rng);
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
            std::string l = std::to_string(k) + (k == 1 ? " card" : " cards");
            if (phase_ == kChallenge && s != lastSeat_)
                l += responses_[static_cast<size_t>(s)] == kPending ? "  - deciding" : "  - decided";
            line2[static_cast<size_t>(s)] = l;
        }
        addTable(sc, viewer, n, counts, line2, waitingOn());
        // A big hand (50 cards) would fan off the screen: draw only as many
        // backs as fit the fan's width, kept centred. The plate gives the count.
        for (Zone& z : sc.zones) {
            if (z.id < kZoneOpponent || z.id >= kZoneOpponent + n || z.w <= 0) continue;
            const float cw = kCardW * z.scale;
            const size_t fit = static_cast<size_t>((z.w - cw) / 6) + 1;
            if (z.cards.size() <= fit) continue;
            const Rect before = zoneRect(z);
            z.cards.resize(fit);
            z.x = before.x + before.w / 2 - zoneRect(z).w / 2;
        }

        Zone pile;
        pile.id = kZonePile;
        pile.lay = Lay::Pile;
        pile.x = kScreenW / 2 - kCardW / 2;
        pile.y = 250;
        pile.showEmpty = true;
        if (!pile_.empty()) pile.cards.push_back(SceneCard{kNoCard, false});
        pile.count = static_cast<int>(pile_.size());
        pile.label = phase_ == kChallenge ? seatName(lastSeat_) + ": " + shedding::countOf(lastCount_, lastClaim_) : "The pile";
        sc.zones.push_back(pile);

        if (!shown_.empty()) {
            Zone z;
            z.id = kZoneShown;
            z.lay = Lay::Row;
            z.scale = 0.6f;
            const float w = static_cast<float>(shown_.size()) * (kCardW * 0.6f + 3.6f);
            z.x = kScreenW / 2 - w / 2;
            z.y = 400;
            for (Card c : shown_) z.cards.push_back(SceneCard{c, true, false, rankOf(c) != shownClaim_, false});
            z.label = shownText_;
            sc.zones.push_back(z);
        }

        std::vector<Card> shown;
        const bool myPlay = seated && phase_ == kPlaying && viewer == turn_;
        if (seated) {
            shown = byRank(hands_[static_cast<size_t>(viewer)]);
            sc.zones.push_back(handZone(shown, nullptr, sel));
        }

        if (phase_ == kOver) {
            sc.prompt = resultText();
        } else if (phase_ == kChallenge) {
            if (seated && responses_[static_cast<size_t>(viewer)] == kPending) {
                sc.prompt = seatName(lastSeat_) + " says: " + shedding::countOf(lastCount_, lastClaim_) + ". Call Cheat?";
                sc.buttons.push_back({kBtnCheat, "Cheat!"});
                sc.buttons.push_back({kBtnLetGo, "Let it go"});
            } else {
                sc.prompt = "Waiting for everyone to decide whether to call Cheat.";
            }
        } else if (myPlay) {
            const auto chosen = selectedCards(sel, kZoneHand, shown);
            const bool ok = !chosen.empty() && static_cast<int>(chosen.size()) <= maxCards();
            const auto claims = allowedClaims();
            sc.prompt = claims.size() == 1 ? "Your turn: play cards face down as " + rankPlural(claims[0]) + "."
                                           : "Your turn: choose cards, then which rank to call.";
            for (int r : claims) sc.buttons.push_back({kBtnClaim + r, "Play as " + rankPlural(r), ok});
        } else {
            sc.prompt = "Waiting for " + seatName(turn_) + ".";
        }

        const auto claims = allowedClaims();
        std::string call;
        for (size_t i = 0; i < claims.size(); ++i) call += (i ? " or " : "") + rankPlural(claims[i]);
        sc.sidebar.push_back("To call next: " + call);
        sc.sidebar.push_back("Pile: " + std::to_string(pile_.size()) + (pile_.size() == 1 ? " card" : " cards"));
        static const char* const orders[] = {"Order: up", "Order: down", "Order: up or down", "Order: same, up or down"};
        // The first play has only one rank to call: say a choice comes later.
        if (lastClaim_ == 0 && order() >= kUpOrDown) sc.sidebar.push_back("Order: Aces, then a choice");
        else sc.sidebar.push_back(orders[std::clamp(order(), 0, 3)]);
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer < 0 || viewer >= seats()) return r;
        const auto shown = byRank(hands_[static_cast<size_t>(viewer)]);
        auto act = [&](const Action& a) {
            if (isLegal(a)) {
                r.act = true;
                r.action = a;
                sel.clear();
            }
        };
        if (p.kind == Pick::ButtonPick) {
            if (p.button == kBtnCheat) act({kRespond, viewer, {1}});
            else if (p.button == kBtnLetGo) act({kRespond, viewer, {0}});
            else if (p.button >= kBtnClaim + 2 && p.button <= kBtnClaim + kAce) {
                const auto chosen = selectedCards(sel, kZoneHand, shown);
                std::vector<int> args{p.button - kBtnClaim};
                args.insert(args.end(), chosen.begin(), chosen.end());
                act({kPlay, viewer, args});
            }
            return r;
        }
        if (p.kind == Pick::CardPick && p.zone == kZoneHand && p.index >= 0 && p.index < static_cast<int>(shown.size()) &&
            phase_ == kPlaying && viewer == turn_)
            toggle(sel, p, static_cast<size_t>(std::min(maxCards(), 52)));
        return r;
    }

protected:
    void doApply(const Action& a) override {
        const int n = seats();
        if (a.type == kPlay) {
            const int claim = a.args[0];
            std::vector<Card> cs(a.args.begin() + 1, a.args.end());
            removeCards(hands_[static_cast<size_t>(a.seat)], cs);
            for (Card c : cs) pile_.push_back(c);
            // Knowledge: the player knows these are in the pile; the others
            // no longer know which of the player's cards are still held.
            for (int v = 0; v < n; ++v) {
                auto& sv = seen_[static_cast<size_t>(v)];
                if (v == a.seat) {
                    for (Card c : cs) sv[static_cast<size_t>(c)] = kInPile;
                } else {
                    for (int& w : sv)
                        if (w == a.seat) w = kUnknown;
                }
            }
            lastSeat_ = a.seat;
            lastCount_ = static_cast<int>(cs.size());
            lastClaim_ = claim;
            need_ = order() == kDown ? rankDown(claim) : rankUp(claim); // shown as "to call next" already
            shown_.clear();
            shownText_.clear();
            say(seatName(a.seat) + " plays " + shedding::countOf(lastCount_, claim) + ".");
            say("You played " + listCards(cs) + ".", a.seat);
            if (hands_[static_cast<size_t>(a.seat)].empty()) say(seatName(a.seat) + " has played their last cards!");
            phase_ = kChallenge;
            for (int s = 0; s < n; ++s) responses_[static_cast<size_t>(s)] = s == a.seat ? kNotAsked : kPending;
            return;
        }
        // kRespond
        responses_[static_cast<size_t>(a.seat)] = a.args[0];
        if (!waitingOn().empty()) return;
        resolve();
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        const int n = seats();
        const auto& mine = seen_[static_cast<size_t>(seat)];
        // Every card whose place this seat doesn't know, in other hands and
        // in the pile, is shuffled among those places.
        std::vector<Card*> slots;
        for (int s = 0; s < n; ++s) {
            if (s == seat) continue;
            for (Card& c : hands_[static_cast<size_t>(s)])
                if (mine[static_cast<size_t>(c)] != s) slots.push_back(&c);
        }
        for (Card& c : pile_)
            if (mine[static_cast<size_t>(c)] != kInPile) slots.push_back(&c);
        shuffleSlots(slots, rng);
        // The others' knowledge and their undecided answers would give their
        // cards away: each now knows only its own (guessed) hand.
        for (int u = 0; u < n; ++u) {
            if (u == seat) continue;
            auto& su = seen_[static_cast<size_t>(u)];
            std::fill(su.begin(), su.end(), kUnknown);
            for (Card c : hands_[static_cast<size_t>(u)]) su[static_cast<size_t>(c)] = u;
            if (responses_[static_cast<size_t>(u)] == 1) responses_[static_cast<size_t>(u)] = 0;
        }
    }

private:
    std::vector<std::vector<Card>> hands_;
    std::vector<Card> pile_; // top is last
    std::vector<std::vector<int>> seen_; // [seat][card]: where that seat knows the card is
    std::vector<int> responses_;
    std::vector<Card> shown_; // the last challenged play, face up
    std::string shownText_;
    int shownClaim_ = 0;
    Phase phase_ = kPlaying;
    int turn_ = 0, lastSeat_ = -1, lastCount_ = 0, lastClaim_ = 0, need_ = kAce, winner_ = -1;

    int order() const { return setup_.opt(kOptOrder); }
    int maxCards() const { return setup_.opt(kOptCount) == 0 ? 4 : 52; }

    void init() {
        const int n = seats();
        seen_.assign(static_cast<size_t>(n), std::vector<int>(52, kUnknown));
        for (int s = 0; s < n; ++s)
            for (Card c : hands_[static_cast<size_t>(s)]) seen_[static_cast<size_t>(s)][static_cast<size_t>(c)] = s;
        responses_.assign(static_cast<size_t>(n), kNotAsked);
        phase_ = kPlaying;
        need_ = kAce;
        lastClaim_ = 0;
    }

    // The ranks the player to play may call.
    std::vector<int> allowedClaims() const {
        if (order() == kUp || order() == kDown || lastClaim_ == 0) return {need_};
        if (order() == kUpOrDown) return {rankDown(lastClaim_), rankUp(lastClaim_)};
        return {rankDown(lastClaim_), lastClaim_, rankUp(lastClaim_)};
    }

    void resolve() {
        const int n = seats();
        // The challenger: of those who called, the nearest to the player's left.
        int challenger = -1;
        std::string callers;
        for (int i = 1; i < n; ++i) {
            const int s = (lastSeat_ + i) % n;
            if (responses_[static_cast<size_t>(s)] != 1) continue;
            if (challenger < 0) challenger = s;
            callers += (callers.empty() ? "" : ", ") + seatName(s);
        }
        std::fill(responses_.begin(), responses_.end(), kNotAsked);
        turn_ = (lastSeat_ + 1) % n;
        phase_ = kPlaying;
        if (challenger < 0) {
            say("Nobody calls Cheat.");
            if (hands_[static_cast<size_t>(lastSeat_)].empty()) finish(lastSeat_);
            return;
        }
        say(callers + (callers.find(',') == std::string::npos ? " calls" : " call") + " Cheat!");
        std::vector<Card> played(pile_.end() - lastCount_, pile_.end());
        bool truth = true;
        for (Card c : played) truth = truth && rankOf(c) == lastClaim_;
        const int picker = truth ? challenger : lastSeat_;
        shown_ = played;
        shownClaim_ = lastClaim_;
        say(seatName(lastSeat_) + "'s cards: " + listCards(played) + (truth ? " - the truth!" : " - a lie!"));
        say(seatName(picker) + " picks up the pile (" + countOf(static_cast<long long>(pile_.size()), "card") + ").");
        shownText_ = seatName(lastSeat_) + (truth ? " told the truth: " : " lied: ") + seatName(picker) + " picks up";
        // Knowledge: everyone saw the turned cards; each knows its own cards
        // from the pile are now with the picker, and the picker sees them all.
        for (int v = 0; v < n; ++v) {
            auto& sv = seen_[static_cast<size_t>(v)];
            for (Card c : pile_)
                if (v == picker || sv[static_cast<size_t>(c)] == kInPile) sv[static_cast<size_t>(c)] = picker;
            for (Card c : played) sv[static_cast<size_t>(c)] = picker;
        }
        for (Card c : pile_) hands_[static_cast<size_t>(picker)].push_back(c);
        pile_.clear();
        if (truth && hands_[static_cast<size_t>(lastSeat_)].empty()) finish(lastSeat_);
    }

    void finish(int w) {
        winner_ = w;
        phase_ = kOver;
        std::ostringstream sum;
        sum << resultText() << "\n\n";
        for (int s : standings()) {
            const size_t k = hands_[static_cast<size_t>(s)].size();
            sum << seatName(s) << ":  " << countOf(static_cast<long long>(k), "card") << " left\n";
        }
        say(resultText());
        pause(sum.str());
    }

    // ---- Computer players -----------------------------------------------------

    // How many turns until `seat` may next be asked to call rank r (up/down
    // orders), so a card of that rank is worth keeping. Large = not soon.
    int turnsUntil(int seat, int r) const {
        if (order() != kUp && order() != kDown) return 6;
        const int n = seats();
        int need = need_;
        int who = turn_;
        for (int t = 0; t < 26; ++t) {
            if (who == seat && need == r && t > 0) return t;
            need = order() == kDown ? rankDown(need) : rankUp(need);
            who = (who + 1) % n;
        }
        return 26;
    }

    Action choosePlay(int seat, int level, tabletop::Rng& rng) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        const auto claims = allowedClaims();
        const int most = std::min(4, maxCards());
        // The truth where possible: all our cards of the best claimable rank.
        int bestRank = claims[0], bestCount = 0;
        for (int r : claims) {
            int k = 0;
            for (Card c : hand) k += rankOf(c) == r;
            if (k > bestCount || (k == bestCount && level >= 2 && turnsUntil(seat, r) < turnsUntil(seat, bestRank)))
                bestRank = r, bestCount = k;
        }
        std::vector<int> args{bestRank};
        if (bestCount > 0) {
            for (Card c : hand)
                if (rankOf(c) == bestRank && static_cast<int>(args.size()) <= most) args.push_back(c);
            // Experts pad a small truthful play with one useless card when the
            // pile is small (a lie found then costs little).
            if (level >= 3 && bestCount < most && bestCount <= 2 && static_cast<int>(hand.size()) > bestCount + 1 &&
                pile_.size() <= 3 && rng.below(3) == 0) {
                Card junk = kNoCard;
                int far = -1;
                for (Card c : hand)
                    if (rankOf(c) != bestRank && turnsUntil(seat, rankOf(c)) > far) far = turnsUntil(seat, rankOf(c)), junk = c;
                if (junk != kNoCard) args.push_back(junk);
            }
            return {kPlay, seat, args};
        }
        // A bluff.
        if (level <= 1) {
            const int k = std::min(static_cast<int>(hand.size()), 1 + rng.below(2));
            std::vector<Card> h = hand;
            rng.shuffle(h);
            for (int i = 0; i < k; ++i) args.push_back(h[static_cast<size_t>(i)]);
            return {kPlay, seat, args};
        }
        // One card of a rank we won't be asked for soon (Normal: the rank we
        // hold fewest of).
        int count[15] = {};
        for (Card c : hand) ++count[rankOf(c)];
        Card pickCard = hand[0];
        int bestScore = -1000000;
        for (Card c : hand) {
            int sc = level >= 3 ? turnsUntil(seat, rankOf(c)) * 10 - count[rankOf(c)] * 3 : -count[rankOf(c)] * 10 - rankOf(c);
            if (sc > bestScore) bestScore = sc, pickCard = c;
        }
        args.push_back(pickCard);
        return {kPlay, seat, args};
    }

    bool decideChallenge(int seat, int level, tabletop::Rng& rng) const {
        const int p = lastSeat_, k = lastCount_, r = lastClaim_;
        const auto& mine = seen_[static_cast<size_t>(seat)];
        const auto& hand = hands_[static_cast<size_t>(seat)];
        const bool goingOut = hands_[static_cast<size_t>(p)].empty();
        int held = 0;
        for (Card c : hand) held += rankOf(c) == r;
        // Cards of rank r we know are not in that play: ours, ours in the
        // pile below it, and turned-up cards others picked up.
        int knownElsewhere = held, knownWithP = 0;
        for (Card c = 0; c < 52; ++c) {
            if (rankOf(c) != r) continue;
            const int w = mine[static_cast<size_t>(c)];
            if (w == kInPile || (w >= 0 && w < seats() && w != seat && w != p)) ++knownElsewhere;
            if (w == p) ++knownWithP;
        }
        const int avail = 4 - knownElsewhere;
        if (k > avail) return level >= 2 || rng.below(2) == 0; // certainly a lie
        if (goingOut) return level >= 2 || rng.below(3) != 0;
        if (level <= 1) return rng.below(8) == 0;
        // Normal: only the sure cases above. (Players mostly tell the truth
        // when they can, so a claim we merely doubt is usually true.)
        if (level == 2) return false;
        // Expert: weigh the chance it's true, given how players play (the
        // truth with all they have; a lie usually with one card).
        if (knownWithP >= k) return false;
        int pool = 0;
        for (Card c = 0; c < 52; ++c) {
            const int w = mine[static_cast<size_t>(c)];
            if (w == kUnknown) ++pool;
        }
        const int good = avail;
        const int h = static_cast<int>(hands_[static_cast<size_t>(p)].size()) + k;
        static const int lieWeight[] = {0, 1000, 250, 80, 30};
        // Hands aren't random: players keep the ranks they will be asked for
        // and bluff away the rest, so the truth is likelier than a deal says.
        const long long truth = shedding::chanceExactly(pool, good, h, k) * 20;
        const long long lie = static_cast<long long>(shedding::chanceExactly(pool, good, h, 0)) * lieWeight[std::min(k, 4)] / 1000;
        if (truth + lie <= 0) return false;
        const long long pt = truth * 1000 / (truth + lie);
        return pt * seats() < 1000;
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Cheat>(s); }

} // namespace

namespace shedding {
std::unique_ptr<Match> cheatAt(const Setup& s, const Position& p) { return std::make_unique<Cheat>(s, p); }
} // namespace shedding

const GameInfo& cheatInfo() {
    static const GameInfo info{
        "cheat",
        "Cheat",
        "Shedding",
        "Play cards face down and call the bluffs.",
        3,
        6,
        4,
        false,
        {
            {"order", "Rank order", "Which rank each player must call.",
             {"Up: Aces, Twos, Threes...", "Down: Aces, Kings, Queens...", "Next rank up or down", "Same rank, or one up or down"}, 0},
            {"count", "Cards per play", "How many cards may be played at once.", {"1 to 4", "Any number"}, 0},
        },
        &create,
        6, // you start with two Aces (the truth), and have no Five for your next turn (a bluff)
    };
    return info;
}

} // namespace ct
