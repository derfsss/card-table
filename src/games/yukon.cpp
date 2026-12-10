// Yukon (docs/rules/yukon.md): Klondike's seven columns with every card
// dealt and no stock. Any face-up card moves, with whatever lies on it;
// foundations are built up by suit from the Ace. Russian Solitaire (build
// in suit) is an option.
#include "families/solosearch/solosearch.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using namespace solitaire;
using solosearch::Searching;

enum Opt { kOptBuild, kOptEmpty };

constexpr std::uint64_t kTutorialSeed = 9; // won by the Normal computer player
constexpr int kFirstFoundation = 0, kFirstColumn = 4, kColumns = 7;
constexpr float kPitch = 100, kGap = 36, kLeft = (kScreenW - (kColumns * kPitch + kGap + kCardW)) / 2, kTop = 44;

class Yukon : public Searching {
public:
    explicit Yukon(const Setup& s) : Searching(s) {
        std::vector<Card> deck = makeDeck();
        rng_.shuffle(deck);
        piles_.resize(kFirstColumn + kColumns);
        // The foundations stand in a column at the right; the tableau has the rest of the table.
        for (int f = 0; f < 4; ++f) {
            Pile& p = piles_[static_cast<size_t>(kFirstFoundation + f)];
            p.kind = Kind::Foundation;
            p.x = kLeft + kColumns * kPitch + kGap;
            p.y = kTop + f * 116;
        }
        // Columns of 1, 6, 7 ... 11 cards: the first all face up, the others
        // with 1 to 6 face-down cards under five face-up ones.
        size_t next = 0;
        for (int c = 0; c < kColumns; ++c) {
            Pile& p = piles_[static_cast<size_t>(kFirstColumn + c)];
            p.kind = Kind::Tableau;
            p.x = kLeft + c * kPitch;
            p.y = kTop;
            const int n = c == 0 ? 1 : c + 5;
            for (int k = 0; k < n; ++k) p.cards.push_back(deck[next++]);
            p.down = c;
        }
        finishDeal();
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Yukon>(*this); }

protected:
    std::unique_ptr<Searching> copy() const override { return std::make_unique<Yukon>(*this); }
    int totalCards() const override { return 52; }

    bool russian() const { return setup_.opt(kOptBuild) == 1; }
    bool kingsOnly() const { return setup_.opt(kOptEmpty) == 0; }

    bool builds(Card under, Card over) const override {
        return rk(under) == rk(over) + 1 && (russian() ? sameSuit(under, over) : otherColour(under, over));
    }

    // Any face-up card may be lifted with everything on it.
    bool canLift(int from, int count) const override {
        const Pile& p = piles_[static_cast<size_t>(from)];
        if (p.kind == Kind::Tableau) return count <= p.up();
        return false;
    }

    bool canMove(int from, int count, int to) const override {
        const Pile& f = piles_[static_cast<size_t>(from)];
        const Pile& t = piles_[static_cast<size_t>(to)];
        const Card base = f.fromTop(count - 1);
        if (t.kind == Kind::Foundation) {
            if (count != 1) return false;
            if (t.empty()) return rk(base) == 1;
            return sameSuit(base, t.top()) && rk(base) == rk(t.top()) + 1;
        }
        if (t.kind != Kind::Tableau) return false;
        if (t.empty()) return !kingsOnly() || rk(base) == kKing;
        return builds(t.top(), base);
    }

    int emptyWorth() const override { return kingsOnly() ? 8 : 20; }

    // Up to a foundation is safe when the cards that could go on it are already up.
    bool safeUp(const Action& a) const override {
        if (a.type != kMove || piles_[static_cast<size_t>(a.args[2])].kind != Kind::Foundation) return false;
        const Card c = piles_[static_cast<size_t>(a.args[0])].top();
        // In Russian Solitaire only the same suit's next card builds on it, and that goes up after it.
        if (rk(c) <= 2 || russian()) return true;
        int opposite = 0;
        for (int f = 0; f < 4; ++f) {
            const Pile& fd = piles_[static_cast<size_t>(kFirstFoundation + f)];
            if (!fd.empty() && isRed(fd.top()) != isRed(c) && rk(fd.top()) >= rk(c) - 1) ++opposite;
        }
        return opposite >= 2;
    }

    void addSidebar(std::vector<std::string>& lines) const override {
        lines.push_back(russian() ? "Building: down in suit (Russian Solitaire)" : "Building: down in alternating colours");
        lines.push_back(kingsOnly() ? "Empty columns: Kings only" : "Empty columns: any card");
        lines.push_back("Face-down cards left: " + std::to_string(tableauDown()));
    }

    // ---- Tutorial -------------------------------------------------------------
    std::vector<TutorialNote> tutorialTour(int /*viewer*/) const override {
        const std::string build = russian() ? "in the same suit: the 6 of Spades on the 7 of Spades"
                                            : "in alternating colours: a red 6 on a black 7";
        return {
            {"Welcome to Yukon. The aim is to move all 52 cards up to the foundations: one pile for each suit, "
             "from the Ace up to the King. Every card is on the table from the start: there is no stock.",
             kPointNothing},
            {"These seven columns are the tableau. A card goes on a card one higher " + build + ".",
             kFirstColumn + 2},
            {"Here is the difference from Klondike: ANY face-up card may move, taking every card on top of it "
             "along, even if those cards are not in order. Only the card you pick up has to fit.",
             kFirstColumn + 4},
            {"When the last face-up card leaves a column, the card under it turns over. " +
                 std::string(kingsOnly() ? "Only a King (with the cards on it) may go into an empty column."
                                         : "Any card (with the cards on it) may go into an empty column."),
             kFirstColumn + 6},
            {"The foundations start with the Aces and build up in suit: Ace, 2, 3 and so on to the King.",
             kFirstFoundation},
            {"To move cards, click a card, then click where it goes. Click a card twice to send it to its "
             "foundation. Give up ends the game when you are stuck; Undo takes moves back.",
             kPointButtons},
        };
    }

    std::string buildReason(Card moving, Card /*onto*/) const override {
        if (russian()) return "same suit, one lower";
        return std::string(isRed(moving) ? "red on black" : "black on red") + ", one lower";
    }
    std::string tip() const override {
        return "Tip: dig out the face-down cards in the long columns on the right; the cards on top of the one "
               "you move can be in any order.";
    }
    std::string stockHelp() const override {
        return "Nothing useful can move now: there is no stock in Yukon. Undo a few moves to try another way, or "
               "press Give up.";
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Yukon>(s); }

} // namespace

const GameInfo& yukonInfo() {
    static const GameInfo info{
        "yukon",
        "Yukon",
        "Solitaire",
        "Like Klondike, but any face-up card can move.",
        1,
        1,
        1,
        true,
        {
            {"build", "Building on the columns", "Alternate colours, or the same suit only (Russian Solitaire).",
             {"Alternate colours", "Same suit (Russian)"}, 0},
            {"empty", "Empty columns", "What may go into an empty column.", {"Kings only", "Any card"}, 0},
        },
        &create,
        kTutorialSeed,
    };
    return info;
}

} // namespace ct
