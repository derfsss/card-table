// Clock (docs/rules/clock.md): twelve piles round a clock face and one in
// the middle. Turn a card, put it face up under the pile of its hour, and
// turn the next card from that pile; the fourth King ends the game. There
// are no decisions, so the player just turns the cards.
#include <algorithm>

#include "families/patience/patience.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using namespace patience;

constexpr int kTurn = 1;
constexpr int kBtnTurn = 1;
constexpr int kCentre = 12; // piles 0..11 are 1 o'clock .. 12 o'clock
constexpr int kPiles = 13;
constexpr std::uint64_t kTutorialSeed = 2;

constexpr float kScale = 0.85f, kStep = 16;
constexpr float kCx = kScreenW / 2, kCy = 388, kRx = 430, kRy = 245;
// sin(30 degrees * hour) in thousandths, for 1 o'clock .. 12 o'clock (no
// trigonometry, so the layout is the same on every machine).
constexpr float kSin[12] = {500, 866, 1000, 866, 500, 0, -500, -866, -1000, -866, -500, 0};

// The pile a card belongs under: Ace 1 o'clock .. Queen 12 o'clock, Kings the centre.
int homeOf(Card c) { return rankOf(c) == kKing ? kCentre : patience::rk(c) - 1; }

std::string pileName(int p) {
    if (p == kCentre) return "the centre";
    return std::to_string(p + 1) + " o'clock";
}

class Clock : public Patience {
public:
    explicit Clock(const Setup& s) : Patience(s) {
        std::vector<Card> deck = makeDeck();
        rng_.shuffle(deck);
        for (size_t i = 0; i < deck.size(); ++i) down_[i % kPiles].push_back(deck[i]);
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Clock>(*this); }

    int downLeft() const {
        int n = 0;
        for (const auto& d : down_) n += static_cast<int>(d.size());
        return n;
    }
    int kingsOut() const { return static_cast<int>(up_[kCentre].size()); }

    std::string resultText() const override {
        if (won_) return "You won! Every card is face up.";
        const int left = downLeft();
        if (kingsOut() == 4)
            return "The fourth King came up with " + std::to_string(left) + (left == 1 ? " card" : " cards") +
                   " still face down.";
        return "Game over: " + std::to_string(left) + " cards still face down.";
    }

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc;
        const float cw = kCardW * kScale, ch = kCardH * kScale, fw = cw + 4 * kStep;
        for (int p = 0; p < kPiles; ++p) {
            Zone z;
            z.id = p;
            z.lay = Lay::Fan;
            z.scale = kScale;
            z.w = fw;
            z.showEmpty = true;
            if (p == kCentre) {
                z.x = kCx - fw / 2;
                z.y = kCy - ch / 2;
                z.label = "Kings";
            } else {
                z.x = kCx + kRx * kSin[p] / 1000 - fw / 2;
                z.y = kCy - kRy * kSin[(p + 3) % 12] / 1000 - ch / 2;
                z.label = std::to_string(p + 1);
            }
            // The face-up cards are tucked under the pile: shown to its left.
            const auto& up = up_[static_cast<size_t>(p)];
            for (size_t i = 0; i < up.size(); ++i) {
                SceneCard c;
                c.card = up[i];
                c.glow = p == lastPile_ && i + 1 == up.size() && moves_ > 0;
                z.cards.push_back(c);
            }
            const auto& dn = down_[static_cast<size_t>(p)];
            for (size_t i = 0; i < dn.size(); ++i) {
                SceneCard c;
                c.up = false;
                c.sel = !done_ && p == cur_ && i + 1 == dn.size();
                z.cards.push_back(c);
            }
            sc.zones.push_back(z);
        }
        if (!done_) sc.buttons.push_back({kBtnTurn, "Turn", true});
        sc.prompt = standardPrompt(viewer, sel);
        if (sc.prompt.empty())
            sc.prompt = "Click Turn (or the raised card at " + pileName(cur_) + ") to turn the next card.";
        sc.sidebar.push_back("Cards turned: " + std::to_string(moves_));
        sc.sidebar.push_back("Still face down: " + std::to_string(downLeft()));
        sc.sidebar.push_back("Kings out: " + std::to_string(kingsOut()) + " of 4");
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        sel.clear();
        if (done_ || viewer != 0) return r;
        const bool turn = (p.kind == Pick::ButtonPick && p.button == kBtnTurn) ||
                          (p.kind != Pick::ButtonPick && p.zone == cur_);
        if (turn) {
            r.act = true;
            r.action = {kTurn, 0, {}};
        }
        return r;
    }

    std::vector<TutorialNote> tutorialTour(int /*viewer*/) const override {
        return {
            {"Welcome to Clock. The cards are dealt face down into twelve piles round a clock face, one for each "
             "hour, and a thirteenth in the middle. The aim is to turn every card face up before the fourth King "
             "comes out.",
             kPointNothing},
            {"Play starts in the middle. The top card is turned and goes face up under the pile of its hour: an Ace "
             "at 1 o'clock, a 7 at 7 o'clock, a Jack at 11 and a Queen at 12.",
             kCentre},
            {"Then the top card of that pile is turned, and so on round the clock. The face-up cards tucked under "
             "a pile are shown to its left.",
             2},
            {"Kings go under the middle pile. When the fourth King comes out the game ends: you win only if "
             "every other card is face up by then.",
             kCentre},
            {"There are no choices to make: it is all in the deal. Click Turn, or the raised card, to turn each "
             "card and watch it go round.",
             kPointButtons},
        };
    }

    std::string tutorialHelp(int seat) const override {
        if (done_ || seat != 0) return resultText();
        std::string s = "The next card comes from the top of the pile at " + pileName(cur_) + ". Click Turn to see it: it goes " +
                        "under the pile of its hour, and the next card comes from there.";
        const int k = kingsOut();
        s += k == 0 ? " No Kings have come out yet." : " " + std::to_string(k) + (k == 1 ? " King is" : " Kings are") + " out.";
        if (k == 3) s += " The next King ends the game.";
        return s;
    }

protected:
    bool canGiveUp() const override { return false; }
    bool legal(const Action& a) const override {
        return a.type == kTurn && a.args.empty() && !down_[static_cast<size_t>(cur_)].empty();
    }
    std::vector<Action> moveList() const override {
        if (down_[static_cast<size_t>(cur_)].empty()) return {};
        return {{kTurn, 0, {}}};
    }

    void play(const Action& /*a*/) override {
        auto& from = down_[static_cast<size_t>(cur_)];
        const Card c = from.back();
        from.pop_back();
        const int to = homeOf(c);
        up_[static_cast<size_t>(to)].push_back(c);
        std::string line = "The " + cardName(c) + " from " + pileName(cur_) + " goes under " + pileName(to) + ".";
        if (to == kCentre) line += " Kings out: " + std::to_string(kingsOut()) + ".";
        say(line);
        lastPile_ = to;
        cur_ = to;
        if (kingsOut() == 4 || down_[static_cast<size_t>(cur_)].empty()) finish(downLeft() == 0);
    }

    Action think(int /*level*/, tabletop::Rng& /*rng*/) const override { return {kTurn, 0, {}}; }

    void hideFrom(int /*seat*/, tabletop::Rng& rng) override {
        std::vector<Card*> slots;
        for (auto& d : down_)
            for (Card& c : d) slots.push_back(&c);
        shuffleSlots(slots, rng);
    }

private:
    std::vector<Card> down_[kPiles]; // face down, top card last
    std::vector<Card> up_[kPiles];   // face up under the pile, in the order placed
    int cur_ = kCentre;              // the pile the next card comes from
    int lastPile_ = -1;
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Clock>(s); }

} // namespace

const GameInfo& clockInfo() {
    static const GameInfo info{
        "clock",
        "Clock",
        "Solitaire",
        "Go round the clock before the Kings come up.",
        1,
        1,
        1,
        true,
        {},
        &create,
        kTutorialSeed,
    };
    return info;
}

} // namespace ct
