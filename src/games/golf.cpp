// Golf (docs/rules/golf.md): seven columns of five, all face up. Play the
// top card of a column onto the waste when it is one higher or lower, or
// turn a new waste card from the stock. Nothing goes on a King. The score
// is the cards left on the table, as in golf: low is good.
#include <algorithm>
#include <numeric>

#include "families/patience/spread.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using namespace patience;

enum Opt { kOptKings, kOptWrap, kOptHoles };
constexpr int kColumns = 7, kRows = 5, kPar = 45;
constexpr float kPitch = 100, kLeft = (kScreenW - (kColumns - 1) * kPitch - kCardW) / 2, kTop = 64, kStepY = 34;
constexpr std::uint64_t kTutorialSeed = 30;

class Golf : public Chain {
public:
    explicit Golf(const Setup& s) : Chain(s) {
        slots_.resize(kColumns * kRows);
        for (int c = 0; c < kColumns; ++c)
            for (int r = 0; r < kRows; ++r) {
                Slot& sl = slots_[static_cast<size_t>(c * kRows + r)];
                sl.x = kLeft + c * kPitch;
                sl.y = kTop + r * kStepY;
                if (r + 1 < kRows) sl.over = {c * kRows + r + 1};
            }
        stockX_ = kScreenW / 2 - 55 - kCardW / 2;
        stockY_ = 420;
        deal();
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Golf>(*this); }

    std::string resultText() const override {
        if (holes() > 1 && static_cast<int>(scores_.size()) == holes())
            return std::string(won_ ? "You won! Nine holes in " : "You lost: nine holes in ") + std::to_string(total()) +
                   " (par is " + std::to_string(kPar) + "). Holes: " + scorecard() + ".";
        if (holes() > 1 && done_)
            return "You lost: you gave up after " + std::to_string(scores_.size()) + " of 9 holes, with a total of " +
                   std::to_string(total()) + (scores_.empty() ? "." : ". Holes: " + scorecard() + ".");
        const int left = cardsLeft(slots_);
        if (left == 0) {
            const int st = static_cast<int>(stock_.size());
            return "You won! Every card is off the table, with " + countOf(st, "card") + " left in the stock: a score of " +
                   std::to_string(-st) + ".";
        }
        return "You lost: " + countOf(left, "card") + " left on the table: a score of " + std::to_string(left) + ".";
    }

    std::vector<TutorialNote> tutorialTour(int /*viewer*/) const override {
        std::vector<TutorialNote> t = {
            {"Welcome to Golf. The aim is to clear all 35 cards from the table onto the waste pile. Like golf, the "
             "score is low for a good round: one point for each card left on the table.",
             kPointNothing},
            {"The bottom card of each column is free. It may go on the waste when it is one higher or one lower "
             "than the waste card, whatever the suit: a 7 or a 9 on an 8.",
             kRows - 1},
            {std::string("This is the waste. Play as many cards onto it as you can, up and down: 8, 9, 8, 7, 6... ") +
                 (kingsBlock() ? "Nothing may go on a King, so a King ends the run." : "A Queen may go on a King.") +
                 (wrap() ? " An Ace and a King count as next to each other." : " An Ace and a King are not next to each other."),
             kWasteZone},
            {"When nothing fits, turn a new card from the stock onto the waste. There is only one pass through "
             "the stock. If you clear the table, each card left in the stock takes a point off your score.",
             kStockZone},
            {"Click a free card to play it, or the stock to turn a card. Give up ends the deal; Undo takes moves "
             "back.",
             kPointButtons},
        };
        if (holes() > 1)
            t.insert(t.begin() + 1, {"You play nine deals, the nine holes of a round, and the scores add up. Par is " +
                                         std::to_string(kPar) + ".",
                                     kPointNothing});
        return t;
    }

protected:
    bool wrap() const override { return setup_.opt(kOptWrap) == 1; }
    bool takes(Card top) const override { return !(kingsBlock() && rankOf(top) == kKing); }

    std::string scoreLine() const override {
        if (holes() == 1) return "";
        // Between the end of a hole and the next deal (the table behind the
        // end-of-hole box), the hole just played.
        const int played = static_cast<int>(scores_.size());
        if (played > 0 && (done_ || dealDone()))
            return "Hole " + std::to_string(played) + " of 9 finished, total " + std::to_string(total());
        return "Hole " + std::to_string(std::min(played + 1, 9)) + " of 9, total " + std::to_string(total());
    }
    std::string tip() const override {
        return "Tip: before you play, look for the longest run you can make, and keep cards that join runs "
               "for later.";
    }

    void dealOver(bool cleared) override {
        const int left = cardsLeft(slots_);
        const int score = cleared ? -static_cast<int>(stock_.size()) : left;
        scores_.push_back(score);
        if (holes() == 1) {
            finish(cleared);
            return;
        }
        const int hole = static_cast<int>(scores_.size());
        const std::string how = cleared ? "the table is cleared with " + countOf(-score, "card") + " left in the stock"
                                        : countOf(left, "card") + " left on the table";
        say("Hole " + std::to_string(hole) + ": " + how + ", a score of " + std::to_string(score) + ". Total " +
            std::to_string(total()) + ".");
        // The end-of-hole box: a heading, this hole, then the scorecard so far.
        std::string box = "Hole " + std::to_string(hole) + " of 9 finished\n\n" + how + ": a score of " +
                          std::to_string(score) + ".\n\nScorecard\n";
        for (int h = 0; h < hole; ++h)
            box += "Hole " + std::to_string(h + 1) + ": " + std::to_string(scores_[static_cast<size_t>(h)]) + "\n";
        box += "Total: " + std::to_string(total()) + " (par for nine holes is " + std::to_string(kPar) + ")";
        if (hole == holes()) {
            finish(total() <= kPar);
            pause(box + "\n\n" + resultText());
            return;
        }
        pause(box);
        deal();
    }

private:
    std::vector<int> scores_;

    bool kingsBlock() const { return setup_.opt(kOptKings) == 0 && !wrap(); }
    int holes() const { return setup_.opt(kOptHoles) == 1 ? 9 : 1; }
    int total() const { return std::accumulate(scores_.begin(), scores_.end(), 0); }
    // The scores so far, hole by hole: "10, 3, -2".
    std::string scorecard() const {
        std::string s;
        for (size_t h = 0; h < scores_.size(); ++h) s += (h ? ", " : "") + std::to_string(scores_[h]);
        return s;
    }

    void deal() {
        std::vector<Card> deck = makeDeck();
        rng_.shuffle(deck);
        dealFrom(deck);
        if (holes() > 1) say("Hole " + std::to_string(scores_.size() + 1) + " of 9 is dealt.");
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Golf>(s); }

} // namespace

const GameInfo& golfInfo() {
    static const GameInfo info{
        "golf",
        "Golf",
        "Solitaire",
        "Clear the columns, one up or one down.",
        1,
        1,
        1,
        true,
        {
            {"kings", "Playing on a King", "Standard: nothing may go on a King. The variant lets a Queen go on a King.",
             {"Nothing", "A Queen"}, 0, 1, 1, 1},
            {"wrap", "Turning the corner", "Whether an Ace and a King count as next to each other (King on Ace, Ace on King).",
             {"No", "Yes"}, 0},
            {"holes", "Deals", "One deal, or a round of nine deals (holes) with the scores added up.",
             {"One", "Nine holes"}, 0},
        },
        &create,
        kTutorialSeed,
    };
    return info;
}

} // namespace ct
