// TriPeaks (docs/rules/tripeaks.md): three overlapping peaks of cards,
// mostly face down. Play free cards onto the waste one higher or lower,
// round the corner from King to Ace; long runs score more.
#include "families/patience/spread.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using namespace patience;

enum Opt { kOptWrap, kOptScoring };
constexpr int kSlots = 28, kFirstBottom = 18;
constexpr float kPitch = 80, kLeft = (kScreenW - 9 * kPitch - kCardW) / 2, kTop = 70, kStepY = 52;
constexpr std::uint64_t kTutorialSeed = 16;

class TriPeaks : public Chain {
public:
    explicit TriPeaks(const Setup& s) : Chain(s) {
        slots_.resize(kSlots);
        // Row 0: the three peak tops (0-2); row 1: six (3-8); row 2: nine (9-17); row 3: ten (18-27).
        for (int k = 0; k < 3; ++k) {
            Slot& t = slots_[static_cast<size_t>(k)];
            t.x = kLeft + 1.5f * kPitch + 3 * kPitch * static_cast<float>(k);
            t.y = kTop;
            t.over = {3 + 2 * k, 4 + 2 * k};
        }
        for (int j = 0; j < 6; ++j) {
            const int k = j / 2, m = j % 2;
            Slot& t = slots_[static_cast<size_t>(3 + j)];
            t.x = kLeft + kPitch + 3 * kPitch * static_cast<float>(k) + kPitch * static_cast<float>(m);
            t.y = kTop + kStepY;
            t.over = {9 + 3 * k + m, 10 + 3 * k + m};
        }
        for (int i = 0; i < 9; ++i) {
            Slot& t = slots_[static_cast<size_t>(9 + i)];
            t.x = kLeft + kPitch / 2 + kPitch * static_cast<float>(i);
            t.y = kTop + 2 * kStepY;
            t.over = {kFirstBottom + i, kFirstBottom + i + 1};
        }
        for (int i = 0; i < 10; ++i) {
            Slot& t = slots_[static_cast<size_t>(kFirstBottom + i)];
            t.x = kLeft + kPitch * static_cast<float>(i);
            t.y = kTop + 3 * kStepY;
        }
        for (Slot& t : slots_) t.up = false;
        stockX_ = kScreenW / 2 - 55 - kCardW / 2;
        stockY_ = 430;
        std::vector<Card> deck = makeDeck();
        rng_.shuffle(deck);
        dealFrom(deck);
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<TriPeaks>(*this); }

    std::string resultText() const override {
        std::string s;
        if (won_) {
            s = "You won! All three peaks are cleared.";
        } else {
            const int n = cardsLeft(slots_);
            s = "Game over: " + std::to_string(n) + (n == 1 ? " card" : " cards") + " left on the peaks.";
        }
        if (scoring()) s += " Score: " + std::to_string(score_) + ".";
        return s;
    }

    std::vector<TutorialNote> tutorialTour(int /*viewer*/) const override {
        return {
            {"Welcome to TriPeaks. The aim is to clear all three peaks by playing every card onto the waste pile.",
             kPointNothing},
            {"A card is free when no card overlaps it. At the start only the bottom row is free and face up. A "
             "free card may go on the waste when it is one higher or one lower, whatever the suit.",
             kFirstBottom + 2},
            {"The other cards are face down. Each turns up as soon as both cards overlapping it are gone. The "
             "card at the top of each peak is the last to come free.",
             1},
            {std::string("This is the waste. Run up and down as far as you can: 5, 6, 7, 6...") +
                 (wrap() ? " The corner turns: a King goes on an Ace and an Ace on a King." : " An Ace and a King are not next to each other.") +
                 (scoring() ? " Each card in a run scores one more than the last: 1, 2, 3 and so on." : ""),
             kWasteZone},
            {std::string("When nothing fits, turn a new card from the stock onto the waste. That ends the run") +
                 (scoring() ? " and costs 5 points." : ".") + " There is only one pass through the stock.",
             kStockZone},
            {std::string("Click a free card to play it, or the stock to turn a card.") +
                 (scoring() ? " Clearing a peak scores 15, and the last of the three 30." : "") +
                 " Give up ends the game; Undo takes moves back.",
             kPointButtons},
        };
    }

protected:
    bool wrap() const override { return setup_.opt(kOptWrap) == 0; }

    void onPlay(int slot, int streak) override {
        if (!scoring()) return;
        score_ += streak;
        if (slot < 3) {
            ++peaks_;
            const int bonus = peaks_ == 3 ? 30 : 15;
            score_ += bonus;
            say("A peak is cleared: " + std::to_string(bonus) + " points.");
        }
    }
    void onTurn() override {
        if (scoring()) score_ -= 5;
    }
    void dealOver(bool cleared) override { finish(cleared); }

    std::string scoreLine() const override {
        if (!scoring()) return "";
        return "Score: " + std::to_string(score_) + (streak_ > 1 ? ", run of " + std::to_string(streak_) : "");
    }
    std::string tip() const override {
        return "Tip: free the face-down cards, and save a card that links two runs for when you need it.";
    }

private:
    int score_ = 0, peaks_ = 0;
    bool scoring() const { return setup_.opt(kOptScoring) == 0; }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<TriPeaks>(s); }

} // namespace

const GameInfo& triPeaksInfo() {
    static const GameInfo info{
        "tripeaks",
        "TriPeaks",
        "Solitaire",
        "Three peaks to clear in long runs up and down.",
        1,
        1,
        1,
        true,
        {
            {"wrap", "Turning the corner", "Whether an Ace and a King count as next to each other (King on Ace, Ace on King).",
             {"Yes", "No"}, 0},
            {"scoring", "Scoring", "Runs: each card in a run scores one more than the last, peaks score a bonus, "
             "and each card turned from the stock costs 5.",
             {"Runs", "None"}, 0},
        },
        &create,
        kTutorialSeed,
    };
    return info;
}

} // namespace ct
